"""Run through dbus-run-session with tests/bus.conf, passing 'private'."""
import asyncio
import os
import tempfile
import time
import zipfile
from pathlib import Path

from integration import (Fixture, Host, ROOT, MOUSE, BOARD, HEADSET, SERVICE, items,
                         pump, serve, until, async_playwright)


async def measure(h, scenario, changes=0):
    proc = Path(f"/proc/{h.process.pid}")
    def cpu():
        return sum(int(path.read_text().split()[0]) for path in (proc / "task").glob("*/schedstat"))
    await asyncio.sleep(.4)
    start, t = cpu(), time.monotonic()
    if changes:
        n = len(h.history["w"])
        for i in range(changes):
            h.saved["w"]["items"][0]["accent"] = f"#{(i*91771)%0x1000000:06x}"
            await h.event("w", "didReceiveSettings")
            await asyncio.sleep(max(0, t+(i+1)/25-time.monotonic()))
        await until(lambda: len(h.history["w"]) == n+changes)
    else:
        await asyncio.sleep(4)
    elapsed = time.monotonic()-t
    usage = (cpu()-start)/1e7/elapsed
    memory = {line.split(":")[0]: int(line.split()[1]) for line in
              (proc/"smaps_rollup").read_text().splitlines()[1:] if line.startswith(("Pss:", "Rss:"))}
    print(h.manifest["Version"], scenario, f"{elapsed:.3f}s {usage:.4f}%", memory, flush=True)


async def benchmark(archive, browser):
    with tempfile.TemporaryDirectory(dir=ROOT/"build", prefix="m175-plugin-perf-") as tmp:
        with zipfile.ZipFile(archive) as z:
            for entry in z.infolist():
                path = Path(z.extract(entry,tmp))
                path.chmod(entry.external_attr >> 16 & 0o755)
        h = Host(next(Path(tmp).iterdir()))
        os.environ["XDG_DATA_HOME"] = str(Path(tmp)/"data")
        async with serve(h.connect,"127.0.0.1",0) as server:
            await h.launch(server.sockets[0].getsockname()[1])
            for key, device in zip("abc", (MOUSE,HEADSET,BOARD)):
                h.saved[key] = items(device)
                await h.change(key, lambda: h.event(key))
                if key == "a":
                    await measure(h,"one")
            await measure(h,"three")
            for key in "abc":
                await h.event(key,"willDisappear")
            h.saved["w"] = items(MOUSE,HEADSET,BOARD)
            await h.change("w",lambda: h.event("w"))
            await measure(h,"wide")
            page = await h.inspector(browser,"w")
            await measure(h,"open")
            await measure(h,"changes",100)
            await page.close()
            await until(lambda: not h.inspectors)
            await measure(h,"closed")
            await h.stop()


async def main():
    task = asyncio.create_task(pump())
    f = Fixture()
    f.bus.request_name(SERVICE)
    async with async_playwright() as pw:
        browser = await pw.chromium.launch(executable_path=os.environ.get("CHROMIUM", "/usr/lib/chromium/chromium"),
                                           args=["--disable-background-networking","--disable-gpu"])
        for version in ["1.0.0"]:
            await benchmark(ROOT/f"dist/taurilanzi/BatteryMonitor-{version}.zip",browser)
        await browser.close()
    task.cancel()


asyncio.run(main())
