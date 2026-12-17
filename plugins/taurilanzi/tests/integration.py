"""Exercise the packaged executable and PI with a private bus and a simulated fork."""
import asyncio
import base64
import json
import os
from pathlib import Path
import struct
import sys
import tempfile
import time
import zipfile
from urllib.parse import urlencode

import dbus.service
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib
from websockets.asyncio.server import serve

if len(sys.argv) == 1:
    os.execvp("dbus-run-session", ["dbus-run-session", "--config-file=" + str(Path(__file__).with_name("bus.conf")), "--", sys.executable, __file__, "private"])
assert sys.argv[1:] == ["private"] and os.environ["DBUS_SESSION_BUS_ADDRESS"].startswith("unix:path=/tmp/")
DBusGMainLoop(set_as_default=True)
ROOT = Path(__file__).resolve().parents[3]
SHIM = Path(os.environ["TAURILANZI_SOURCE"]) / "src-tauri/src/plugins/shim.js"
OUT = ROOT / "build/evidence/m175-plugin/screens"
OUT.mkdir(parents=True, exist_ok=True)
SERVICE = "org.batterymonitor.Service1"
API = "org.batterymonitor.Monitor1"
PROPS = "org.freedesktop.DBus.Properties"
MOUSE = "usb:373b:12cc:0503:01"
HEADSET = "usb:3837:6011:03"
BOARD = "hidpp:fixture"
GROUP = "bt:fixture"


def current(name, kind, level):
    return dict(Name=name, Kind=kind, Availability="current", Percent=dbus.Int32(level),
                Connection="responding", Charge="charging", Experimental=True)


class Fixture(dbus.service.Object):
    def __init__(self):
        self.bus = dbus.SessionBus(private=True)
        super().__init__(self.bus, "/org/batterymonitor/Monitor1")
        self.calls = 0
        self.prefs = []
        self.data = {MOUSE: current("Ghost", "mouse", 76), HEADSET: current("V9 Pro 2", "headset", 82),
                     BOARD: current("Teclado", "keyboard", 48)}
        for part, value in zip(("left", "right", "case"), (72, 64, 91)):
            self.data[GROUP + "/" + part] = dict(current("AirPods · " + part, "headset", value),
                                                ParentId=GROUP, Component=part)

    def snapshot(self):
        entries = {k: dbus.Dictionary(v, signature="sv") for k, v in self.data.items()}
        return {"Devices": dbus.Dictionary(entries, signature="sv"),
                "SettingsJson": json.dumps({"devices": self.prefs})}

    @dbus.service.method(PROPS, in_signature="s", out_signature="a{sv}")
    def GetAll(self, interface):
        assert interface == API
        self.calls += 1
        return self.snapshot()

    @dbus.service.signal(PROPS, signature="sa{sv}as")
    def PropertiesChanged(self, interface, changes, invalid):
        pass

    def publish(self):
        self.PropertiesChanged(API, self.snapshot(), [])


async def pump():
    context = GLib.MainContext.default()
    while True:
        while context.pending():
            context.iteration(False)
        await asyncio.sleep(.005)


async def until(check):
    async with asyncio.timeout(6):
        while not check():
            await asyncio.sleep(.01)


class Host:
    def __init__(self, package):
        self.path = package
        self.manifest = json.loads((package / "manifest.json").read_text())
        self.uuid = self.manifest["UUID"]
        assert package.name == self.uuid + ".sdPlugin"
        assert [a["UUID"] for a in self.manifest["Actions"]] == [self.uuid + s for s in (".device", ".dashboard")]
        self.history = {}
        self.saved = {}
        self.main = None
        self.inspectors = {}

    async def connect(self, ws):
        registration = json.loads(await ws.recv())
        if registration == {"event": "registerPlugin", "uuid": self.uuid}:
            self.main = ws
            async for data in ws:
                m = json.loads(data)
                key = m["context"]
                if m["event"] == "setImage":
                    self.history.setdefault(key, []).append(m["payload"]["image"])
                elif key in self.inspectors:
                    await self.inspectors[key].send(data)
        else:
            assert registration["event"] == "registerPropertyInspector"
            key = registration["uuid"]
            assert registration["taurilanzi"]["action"] == self.message(key, "")["action"]
            self.inspectors[key] = ws
            async for data in ws:
                m = json.loads(data)
                if m["event"] == "setSettings":
                    self.saved[key] = m["payload"]
                    await self.event(key, "didReceiveSettings")
                else:
                    await self.main.send(data)
            del self.inspectors[key]
            if self.main:
                await self.event(key, "propertyInspectorDidDisappear")

    async def launch(self, port):
        self.port = port
        self.process = await asyncio.create_subprocess_exec(
            self.path / self.manifest["CodePathLin"], "-port", str(port), "-pluginUUID", self.uuid,
            "-registerEvent", "registerPlugin", "-info", "{}", cwd=self.path)
        await until(lambda: self.main)

    async def stop(self):
        await self.main.close()
        self.main = None
        assert await asyncio.wait_for(self.process.wait(), 3) == 0

    def message(self, key, event):
        wide = key.startswith("w")
        return dict(context=key, event=event, action=self.uuid + (".dashboard" if wide else ".device"),
                    payload=dict(settings=self.saved.get(key, {}), width=452 if wide else 196, height=196))

    async def event(self, key, event="willAppear"):
        await self.main.send(json.dumps(self.message(key, event)))

    async def change(self, key, fn):
        n = len(self.history.get(key, []))
        await fn()
        await until(lambda: len(self.history.get(key, [])) > n)
        return self.history[key][-1]

    def capture(self, key, name):
        data = base64.b64decode(self.history[key][-1].split(",")[1])
        assert data.startswith(b"\x89PNG")
        assert struct.unpack(">II", data[16:24]) == (452 if key.startswith("w") else 196, 196)
        (OUT / (name + ".png")).write_bytes(data)

    async def inspector(self, browser, key):
        page = await browser.new_page(viewport={"width": 400, "height": 640})
        page.set_default_timeout(4000)
        page.on("pageerror", lambda error: print("PI error", error))
        config = {"streamDeck": {"port": self.port, "info": {}, "plugin": self.uuid, "device": "fixture"}}
        await page.add_init_script("window.__TAURILANZI__ = " + json.dumps(config) + ";\n" + SHIM.read_text())
        query = urlencode(dict(actionid=key, uuid=self.message(key, "")["action"],
                               settings=json.dumps(self.saved[key]), key="0_0"))
        await page.goto((self.path / self.manifest["PropertyInspectorPath"]).as_uri() + "?" + query)
        await page.wait_for_function("document.querySelector('#status').textContent.includes('conectado')")
        await page.wait_for_function("document.querySelector('#image').naturalWidth > 0")
        return page


def items(*ids):
    return {"items": [{"id": i, "accent": color} for i, color in
                      zip(ids, ("#89e5c2", "#89c6ff", "#ffcf83", "#ffffff"))]}


async def show(page, section, opened=True):
    await page.locator("#" + section).evaluate("(el,value)=>el.open=value", opened)


def pixels(png):
    import gi
    gi.require_version("GdkPixbuf", "2.0")
    from gi.repository import GdkPixbuf
    loader = GdkPixbuf.PixbufLoader.new_with_type("png")
    loader.write(base64.b64decode(png.split(",")[1]))
    loader.close()
    return loader.get_pixbuf().get_pixels()


async def advanced(h, f):
    async def set_style(key, data):
        h.saved[key] = data
        return await h.change(key, lambda: h.event(key, "didReceiveSettings"))
    base = h.saved["w"]
    old = h.saved["a"]
    original_png = h.history["a"][-1]
    for size in (16, 32, 52):
        seen = set()
        for kind in "mouse headset keyboard earbuds controller microphone speaker battery".split():
            card = dict(id=MOUSE, iconCollection="solid", iconSolid=kind, iconSize=size,
                        iconColor="#ae91dc", iconOpacity=75, iconX=14, iconY=6,
                        percent=False, mode="hidden", bar=False)
            raw = pixels(await set_style("a", {"bgMode":"transparent", "items":[card]}))
            alpha = raw[3::4]
            assert min(alpha) == 0 and 188 <= max(alpha) <= 192, (kind, size, max(alpha))
            assert all(abs(a-b)<=2 for a,b in zip(raw[4*alpha.index(max(alpha)):][:3], (174,145,220)))
            assert all(112-size//2 <= i%196 < 112+size//2 for i,a in enumerate(alpha) if a)
            seen.add(raw)
        assert len(seen) == 8
    for key, n in [("a",1), ("w",1), ("w",2), ("w",3)]:
        data = items(*[MOUSE, HEADSET, BOARD][:n])
        for entry in data["items"]:
            entry.update(iconCollection="solid")
        await set_style(key,data)
        h.capture(key, "solid-device" if key == "a" else f"solid-wide-{n}")
    before = pixels(h.history["w"][-1])
    data["items"][1].update(iconCollection="outline")
    mixed = pixels(await set_style("w", data))
    h.capture("w", "mixed-wide")
    assert before != mixed and all(150 <= (i//4)%452 < 301 and i//(4*452) < 68
                                    for i,(a,b) in enumerate(zip(before,mixed)) if a != b)
    assert await set_style("a",old) == original_png
    print("PASS eight Solid masks, tint, opacity, positioning and Outline restoration")
    three = items(MOUSE, HEADSET, BOARD)
    three["items"][0].update(iconSize=33, iconX=-8, iconY=2, iconOpacity=75)
    three["items"][1].update(iconSize=48, iconColor="#d598ff", iconX=6)
    three["items"][2].update(iconSize=55, iconY=-5, iconColor="#ffa765")
    before = pixels(await set_style("w", three))
    h.capture("w","independent")
    three["items"][1]["iconSize"] = 25
    after = pixels(await set_style("w", three))
    assert len(before) == 452*196*4
    changed = [divmod(i//4,452) for i,(x,y) in enumerate(zip(before,after)) if x!=y]
    assert changed and all(150<=x<301 and y<68 for y,x in changed)
    grouped=items(MOUSE,HEADSET,GROUP)
    grouped["items"][2].update(icon="headset",iconSize=36,partBars=True,levelColor=True,battery="gradient")
    await set_style("w",grouped)
    h.capture("w","group-styled")
    await set_style("w",base)
    original=h.saved["a"]
    default=h.history["a"][-1]
    await set_style("a", {"items":[dict(id=MOUSE,mode="hidden",icon="hidden",bar=False,percentSize=76,percentY=-14)]})
    h.capture("a","minimal")
    await set_style("a", {"items":[dict(id=MOUSE,mode="custom",text="Estúdio",labelWeight=700,labelSize=24,accent="#ffbd82")]})
    h.capture("a","named")
    await set_style("a", {"items":[dict(id=MOUSE,showCharge=True)]})
    assert h.history["a"][-1] == default
    for device in (HEADSET, BOARD):
        await set_style("a",items(device))
        prev=h.history["a"][-1]
        h.saved["a"]["items"][0]["showCharge"]=True
        await h.event("a","didReceiveSettings")
        await asyncio.sleep(.1)
        assert (h.history["a"][-1]!=prev)==(device==BOARD)
    for mode, expected in [("threshold", (255,115,123)),("gradient",(166,226,178))]:
        data={"items":[dict(id=MOUSE,battery=mode,critical=76,warning=90,levelColor=True)]}
        raw=pixels(await set_style("a",data))
        pos=4*(170*196+30)
        if mode=="gradient":
            expected=tuple(round(a*.24+b*.76) for a,b in zip((255,115,123),(137,229,194)))
        assert tuple(raw[pos:pos+3])==expected
    assert await set_style("a",original)==default
    print("PASS icon pixel isolation, charging policy, threshold and gradient values")


async def exercise(h, f):
    async def publish():
        f.publish()

    async def quiet():
        await asyncio.sleep(.16)
        counts = {k: len(v) for k, v in h.history.items()}
        f.publish()
        await asyncio.sleep(.2)
        assert counts == {k: len(v) for k, v in h.history.items()}

    h.saved["a"] = items(MOUSE)
    offline = await h.change("a", lambda: h.event("a"))
    h.capture("a", "offline")
    f.bus.request_name(SERVICE)
    await until(lambda: f.calls == 1 and h.history["a"][-1] != offline)
    original = h.history["a"][-1]
    h.capture("a", "device")
    h.saved["a"]["items"][0]["font"] = "Missing fixture font"
    n = len(h.history["a"])
    await h.event("a", "didReceiveSettings")
    await quiet()
    assert len(h.history["a"]) == n
    h.saved["a"] = items(MOUSE)
    await h.event("a", "didReceiveSettings")
    h.saved["b"] = {"items": [{"id": MOUSE, "mode": "custom", "text": "Mouse", "bar": False}]}
    assert await h.change("b", lambda: h.event("b")) != original
    await h.event("a", "keyDown")
    await quiet()
    for n in range(1, 4):
        h.saved["w"] = items(*[MOUSE, HEADSET, BOARD][:n])
        await h.change("w", lambda: h.event("w", "willAppear" if n == 1 else "didReceiveSettings"))
        h.capture("w", "wide-" + str(n))
    h.saved["w"] = items(MOUSE, HEADSET, BOARD, GROUP)
    count = len(h.history["w"])
    await h.event("w", "didReceiveSettings")
    await quiet()
    assert len(h.history["w"]) == count
    h.saved["w"] = items(MOUSE, HEADSET, GROUP)
    await h.change("w", lambda: h.event("w", "didReceiveSettings"))
    h.capture("w", "components")
    h.saved["part"] = items(GROUP + "/left")
    await h.change("part", lambda: h.event("part"))
    await h.event("part", "willDisappear")
    await h.event("w", "willDisappear")
    before = len(h.history["b"])
    f.prefs = [{"id": MOUSE, "original": "Old name"}]
    f.data[MOUSE]["Name"] = "New name"
    assert await h.change("a", publish) != original
    f.data[MOUSE]["Name"] = "Ghost"
    assert await h.change("a", publish) == original
    f.prefs = [{"id": MOUSE, "name": "Novo nome"}]
    assert await h.change("a", publish) != original
    f.prefs = []
    assert await h.change("a", publish) == original
    assert len(h.history["b"]) == before
    await h.event("b", "willDisappear")
    mouse = f.data[MOUSE]
    for value in range(101):
        mouse["Percent"] = dbus.Int32(value)
        await h.change("a", publish)
        if value in (0, 100):
            h.capture("a", "level-" + str(value))
    assert len(set(h.history["a"][-101:])) == 101
    mouse["Percent"] = dbus.Int32(101)
    missing = await h.change("a", publish)
    h.capture("a", "unavailable")
    mouse.update(Availability="stale", LastPercent=dbus.Int32(76), Retained=True,
                 LastValidMs=dbus.Int64(time.monotonic()*1000 - 90000))
    assert await h.change("a", publish) == original
    mouse["Retained"] = False
    assert await h.change("a", publish) == missing
    mouse["LastValidMs"] = dbus.Int64(time.monotonic()*1000 - 59600)
    assert await h.change("a", publish) == original
    await until(lambda: h.history["a"][-1] == missing)
    f.data[MOUSE] = current("Ghost", "mouse", 76)
    assert await h.change("a", publish) == original
    assert len(h.history["b"]) == before and f.calls == 1
    f.bus.release_name(SERVICE)
    await until(lambda: h.history["a"][-1] == offline)
    previous_owner = f.bus.get_unique_name()
    f = Fixture()
    assert f.bus.get_unique_name() != previous_owner
    f.bus.request_name(SERVICE)
    await until(lambda: h.history["a"][-1] == original and f.calls == 1)
    print("PASS levels, identities, visibility, expiry, owner, deduplication, capacity")
    h.saved["w"] = items(MOUSE, HEADSET)
    await h.change("w", lambda: h.event("w"))
    if os.getenv("CHECK_PLUGIN_EVENTS"):
        # CI uses different host fonts. Geometry and PNG signatures were checked at capture.
        await h.stop()
        return
    for name in ("device", "wide-1", "wide-2", "wide-3", "components", "offline", "level-100"):
        assert (OUT / (name + ".png")).read_bytes() == (ROOT / "docs/assets/screenshots" / (name + ".png")).read_bytes(), name
    print("PASS Reference PNG identity")
    if os.getenv("CHECK_RENDER"):
        await h.stop()
        return
    await advanced(h, f)
    from playwright.async_api import async_playwright
    async with async_playwright() as pw:
        browser = await pw.chromium.launch(executable_path=os.environ.get("CHROMIUM", "/usr/lib/chromium/chromium"),
                                           args=["--disable-background-networking", "--disable-gpu"])
        for key in ("a", "w"):
            page = await h.inspector(browser, key)
            assert await page.locator("#image").get_attribute("src") == h.history[key][-1]
            if key == "w":
                await page.locator("#add").click()
                await page.locator(".row select").last.select_option(BOARD)
                await page.get_by_label("Mover para cima").last.click()
                await until(lambda: h.saved[key]["items"][1]["id"] == BOARD)
                assert await page.locator("#add").is_hidden()
                await show(page, "icons")
                await page.fill("#iconSize", "39")
                await page.fill("#iconX", "11")
                await page.locator("#icons .pair input").fill("#ffcf83")
                await page.wait_for_timeout(200)
                assert h.saved[key]["items"][1]["iconSize"] == 39
                assert "iconSize" not in h.saved[key]["items"][0]
                await page.get_by_text("Restaurar ícone").click()
                await until(lambda: "iconSize" not in h.saved[key]["items"][1])
                await page.fill("#iconSize", "43")
                await page.locator("#icons .pair input").fill("#ffcf83")
                await page.locator("#tabs button").last.click()
                await page.fill("#iconY","-5")
                await show(page, "icons", False)
                await show(page,"appearance")
                await page.get_by_text("Restaurar aparência do dispositivo").click()
                await until(lambda: "accent" not in h.saved[key]["items"][2])
                assert h.saved[key]["items"][1]["iconSize"] == 43
                await page.get_by_text("Restaurar aparência da tecla").click()
                await until(lambda: all(set(i)=={"id"} for i in h.saved[key]["items"]))
                assert [i["id"] for i in h.saved[key]["items"]] == [MOUSE,BOARD,HEADSET]
                await show(page,"appearance",False)
                await show(page,"layout")
                await page.get_by_role("button",name="Mínimo",exact=True).click()
                await until(lambda: h.saved[key]["items"][2].get("icon")=="hidden")
                await page.get_by_role("button",name="Clássico",exact=True).click()
                await show(page,"layout",False)
                await page.locator("#tabs button").nth(1).click()
                await show(page,"icons")
                await page.fill("#iconSize","43")
                await page.locator("#icons .pair input").fill("#ffcf83")
                await show(page,"icons",False)
            else:
                assert await page.locator("#add").is_hidden()
                await show(page,"caption")
                await page.select_option("#mode","hidden")
                await page.select_option("#mode","custom")
                await page.get_by_label("Legenda").fill("Meu mouse")
                await show(page,"levels")
                await page.fill("#font","DejaVu")
                await page.wait_for_timeout(180)
                await page.evaluate("scrollTo(0,0)")
                await page.screenshot(path=OUT/"fonts.png",full_page=True)
                await page.get_by_role("button", name="DejaVu Serif",exact=True).click()
                await until(lambda: h.saved[key]["items"][0].get("font") == "DejaVu Serif")
                await show(page,"backdrop")
                await page.select_option("#bgMode","transparent")
                await until(lambda: h.saved[key].get("transparent"))
                await asyncio.sleep(.15)
                h.capture(key, "alpha")
                assert await page.evaluate("""() => {
                    const ctx = document.createElement('canvas').getContext('2d')
                    const img = document.querySelector('#image')
                    ctx.drawImage(img, 0, 0)
                    if (ctx.getImageData(0,0,1,1).data[3] !== 0) return false
                    ctx.fillStyle = '#981234'
                    ctx.fillRect(0,0,196,196)
                    ctx.drawImage(img,0,0)
                    return ctx.getImageData(0,0,1,1).data.join() === '152,18,52,255'
                }""")
                await page.select_option("#bgMode","gradient")
                await page.fill("#angle","125")
                await page.get_by_label("Paleta · Cor final").click()
                await page.locator('.picker:not([hidden]) .swatches button').nth(12).click()
                await page.wait_for_timeout(150)
                await page.evaluate("scrollTo(0,0)")
                await page.screenshot(path=OUT/"palette.png",full_page=True)
                await page.locator('.picker:not([hidden]) .sv').click(position={"x":162,"y":34})
                await page.locator('.picker:not([hidden]) .hue').press("ArrowRight")
                await page.locator('.picker:not([hidden]) .row input').fill("204")
                await page.wait_for_timeout(180)
                await page.evaluate("scrollTo(0,0)")
                await page.screenshot(path=OUT/"picker.png",full_page=True)
                h.capture(key,"gradient")
                await show(page,"backdrop",False)
                await show(page,"icons")
                await page.select_option("#icon","custom")
                svg = b'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 80 40"><path fill="#ffcf83" d="M0 20 20 0 40 20 60 0 80 20 60 40 40 20 20 40Z"/></svg>'
                def upload(data):
                    return page.set_input_files("#iconFile",dict(name="test.svg",mimeType="image/svg+xml",buffer=data))
                await upload(svg.replace(b'<path',b'<script>alert(1)</script><path'))
                await page.wait_for_function("document.querySelector('#notice').textContent.includes('SVG')")
                assert "iconAsset" not in h.saved[key]["items"][0]
                await upload(svg)
                await until(lambda: h.saved[key]["items"][0].get("iconAsset"))
                await page.fill("#iconSize","68")
                await page.wait_for_timeout(180)
                h.capture(key,"custom-icon")
                raw=pixels(h.history[key][-1])
                ink=[divmod(i//4,196) for i in range(0,196*68*4,4) if raw[i:i+3]==bytes.fromhex("ffcf83")]
                assert max(x for y,x in ink)-min(x for y,x in ink) in range(64,69)
                assert max(y for y,x in ink)-min(y for y,x in ink) in range(30,35)
                custom = h.history[key][-1]
                asset = h.saved[key]["items"][0]["iconAsset"]
                await page.select_option("#iconCollection","solid")
                await page.select_option("#iconSolid","microphone")
                await until(lambda: h.saved[key]["items"][0].get("iconSolid") == "microphone")
                await until(lambda: h.history[key][-1] != custom)
                assert h.saved[key]["items"][0]["iconAsset"] == asset
                await page.select_option("#iconCollection","outline")
                await until(lambda: h.history[key][-1] == custom)
                await show(page,"backdrop")
                await page.select_option("#bgMode","image")
                background = await page.evaluate("""() => {
                    const canvas = document.createElement("canvas")
                    canvas.width = 380
                    canvas.height = 196
                    const ctx = canvas.getContext("2d")
                    ctx.fillStyle = "#132038"
                    ctx.fillRect(0,0,380,196)
                    for (let i = 0; i < 10; i++) {
                      ctx.fillStyle = i%2 ? "#295578" : "#253859"
                      ctx.beginPath()
                      ctx.arc(350-i*35, 175, 90-i*5, 0, 2*Math.PI)
                      ctx.fill()
                    }
                    return canvas.toDataURL().split(",")[1]
                }""")
                await page.set_input_files("#bgFile",dict(name="waves.png", mimeType="image/png",
                                                          buffer=base64.b64decode(background)))
                await until(lambda: h.saved[key].get("bgAsset"))
                await page.select_option("#fit","contain")
                await page.select_option("#fit","cover")
                await page.fill("#bgX","70")
                await page.fill("#opacity","85")
                await page.wait_for_timeout(180)
                h.capture(key,"image")
                await page.select_option("#bgMode","gradient")
                await page.fill("#opacity","100")
                await page.evaluate("document.querySelectorAll('details').forEach(d=>d.open=true)")
                await page.wait_for_timeout(150)
                await page.evaluate("scrollTo(0,0)")
                await page.screenshot(path=OUT/"inspector-full.png",full_page=True)
                await page.evaluate("document.querySelectorAll('#sections details').forEach(d=>d.open=d.id==='icons')")
                await page.set_viewport_size({"width":290,"height":620})
                assert await page.evaluate("document.documentElement.scrollWidth <= innerWidth")
                await page.set_viewport_size({"width":400,"height":640})
            await asyncio.sleep(.25)
            assert await page.locator("#image").get_attribute("src") == h.history[key][-1]
            await page.evaluate("scrollTo(0,0)")
            await page.screenshot(path=OUT / ("inspector-" + key + ".png"), full_page=True)
            await page.close()
            await until(lambda: key not in h.inspectors)
        await browser.close()
    last = {key: h.history[key][-1] for key in ("a", "w")}
    await h.stop()
    await h.launch(h.port)
    await until(lambda: f.calls == 2)
    await asyncio.sleep(.1)
    for key, expected in last.items():
        assert await h.change(key, lambda: h.event(key)) == expected
    await h.change("b", lambda: h.event("b"))
    await quiet()
    print("PASS inspector, preview, order, saved settings replay after restart")
    proc = Path(f"/proc/{h.process.pid}")
    def ticks():
        return sum(map(int, (proc / "stat").read_text().split()[13:15]))
    t0 = ticks()
    await asyncio.sleep(5)
    print("Idle 3 contexts, 5 s:", ticks()-t0, "ticks at", os.sysconf("SC_CLK_TCK"), "Hz")
    print(*(s for s in (proc / "smaps_rollup").read_text().splitlines() if s.startswith(("Rss:", "Pss:"))))
    await h.stop()
    return f  # Keep the replacement bus owner alive during archive replay.


async def main():
    task = asyncio.create_task(pump())
    fixture = Fixture()
    with tempfile.TemporaryDirectory(dir=ROOT / "build", prefix="m175-plugin-test-") as tmp:
        with zipfile.ZipFile(ROOT / "dist/taurilanzi/BatteryMonitor-1.0.0.zip") as z:
            assert z.testzip() is None
            for entry in z.infolist():
                file = Path(z.extract(entry, tmp))
                file.chmod(entry.external_attr >> 16 & 0o755)
        host = Host(next(Path(tmp).iterdir()))
        os.environ["XDG_DATA_HOME"] = str(Path(tmp) / "data")
        async with serve(host.connect, "127.0.0.1", 0) as server:
            await host.launch(server.sockets[0].getsockname()[1])
            fixture = await exercise(host, fixture)
            if fixture is None:  # Headless event or render check
                task.cancel()
                return
            # Replay the same serialized placements and XDG image store across
            # a fresh import, without touching the real plugin directory.
            saved = json.dumps(host.saved)
            expected = {key: host.history[key][-1] for key in ("a", "w")}
            for version in ("1.0.0",):
                with zipfile.ZipFile(ROOT / f"dist/taurilanzi/BatteryMonitor-{version}.zip") as archive:
                    for entry in archive.infolist():
                        path = Path(archive.extract(entry, tmp))
                        path.chmod(entry.external_attr >> 16 & 0o755)
                host.manifest = json.loads((host.path/"manifest.json").read_text())
                assert host.manifest["Version"] == version
                host.saved = json.loads(saved)
                counts = {key: len(host.history[key]) for key in expected}
                calls = fixture.calls
                await host.launch(host.port)
                await until(lambda: fixture.calls > calls)
                for key, image in expected.items():
                    await host.event(key)
                    await until(lambda: host.history[key][-1] == image and len(host.history[key]) > counts[key])
                await host.stop()
                print("PASS placement and image replay", version)
    task.cancel()


if __name__ == "__main__":
    asyncio.run(main())
