"""Five-minute packaged plugin sample. One private bus per scenario."""
import asyncio
import json
import os
import tempfile
import time
import zipfile
from pathlib import Path

import dbus
from integration import (Fixture, Host, ROOT, MOUSE, BOARD, HEADSET, SERVICE, items,
                         pump, serve, until, async_playwright)


def sample(pid):
    proc = Path(f"/proc/{pid}")
    threads = list((proc / "task").iterdir())
    assert not any((thread/"children").read_text().strip() for thread in threads)
    cpu = sum(int((thread/"schedstat").read_text().split()[0]) for thread in threads)
    mem = {line.split(":")[0]: int(line.split()[1]) for line in
           (proc/"smaps_rollup").read_text().splitlines() if line.startswith(("Pss:", "Rss:"))}
    return time.monotonic(), cpu, mem


async def measure(h, f, scenario):
    await asyncio.sleep(1)
    start, cpu, initial = sample(h.process.pid)
    def frames():
        return sum(map(len, h.history.values()))
    original = frames()
    print(json.dumps(dict(seconds=0, **initial)), flush=True)
    edits = 0
    for second in range(300):
        if scenario == "battery" and second % 10 == 0:
            f.data[MOUSE]["Percent"] = dbus.Int32(75-second//10)
            f.publish()
            edits += 1
        if scenario == "appearance":
            for index in range(25):
                h.saved["w"]["items"][0]["accent"] = f"#{(edits*91771)%0x1000000:06x}"
                await h.event("w", "didReceiveSettings")
                edits += 1
                await asyncio.sleep(max(0, start+second+(index+1)/25-time.monotonic()))
        await asyncio.sleep(max(0, start+second+1-time.monotonic()))
        if (second+1) % 10 == 0:
            now, used, mem = sample(h.process.pid)
            print(json.dumps(dict(seconds=round(now-start, 3), frames=frames()-original,
                                  cpu=round((used-cpu)/1e7/(now-start), 5), **mem)), flush=True)
    await until(lambda: frames()-original == edits)
    print("PASS", scenario, edits, flush=True)


async def main():
    scenario = os.environ["SCENARIO"]
    task = asyncio.create_task(pump())
    f = Fixture()
    f.bus.request_name(SERVICE)
    with tempfile.TemporaryDirectory(dir=ROOT/"build", prefix="m175-load-") as tmp:
        with zipfile.ZipFile(ROOT/"dist/taurilanzi/BatteryMonitor-1.0.0.zip") as z:
            for entry in z.infolist():
                Path(z.extract(entry,tmp)).chmod(entry.external_attr >> 16 & 0o755)
        h = Host(next(Path(tmp).iterdir()))
        os.environ["XDG_DATA_HOME"] = str(Path(tmp)/"data")
        async with serve(h.connect,"127.0.0.1",0) as server, async_playwright() as pw:
            await h.launch(server.sockets[0].getsockname()[1])
            devices = (MOUSE, HEADSET, BOARD)
            keys = "a" if scenario == "one" else "abc" if scenario == "three" else "w"
            for key, device in zip(keys, devices):
                h.saved[key] = items(*devices) if key == "w" else items(device)
                for card in h.saved[key]["items"]:
                    card["iconCollection"] = "solid"
                await h.change(key, lambda: h.event(key))
            browser = None
            if scenario in ("open", "closed", "appearance"):
                browser = await pw.chromium.launch(executable_path=os.environ.get("CHROMIUM", "/usr/lib/chromium/chromium"),
                    args=["--disable-background-networking","--disable-gpu"])
                page = await h.inspector(browser,"w")
                if scenario == "closed":
                    await page.close()
                    await until(lambda: not h.inspectors)
            try:
                await measure(h, f, scenario)
            finally:
                if browser:
                    await browser.close()
                await h.stop()
    task.cancel()


asyncio.run(main())
