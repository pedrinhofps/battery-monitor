import asyncio
import json
import os
import tempfile
import sys
import zipfile
from pathlib import Path
from urllib.parse import urlencode
from integration import Fixture, Host, ROOT, MOUSE, SERVICE, SHIM, items, pump, serve, until


async def main():
    task = asyncio.create_task(pump())
    fixture = Fixture()
    fixture.bus.request_name(SERVICE)
    with tempfile.TemporaryDirectory(dir=ROOT/"build", prefix="m175-plugin-webkit-") as tmp:
        with zipfile.ZipFile(ROOT/"dist/taurilanzi/BatteryMonitor-1.0.0.zip") as z:
            for entry in z.infolist():
                path = Path(z.extract(entry,tmp))
                path.chmod(entry.external_attr >> 16 & 0o755)
        h = Host(next(Path(tmp).iterdir()))
        env = dict(os.environ, XDG_RUNTIME_DIR=tmp, XDG_DATA_HOME=tmp, HOME=tmp, GDK_BACKEND="broadway",
                   BROADWAY_DISPLAY=":174", WEBKIT_DISABLE_DMABUF_RENDERER="1", NO_AT_BRIDGE="1")
        daemon = await asyncio.create_subprocess_exec("broadwayd","-u",tmp+"/display",":174",env=env)
        try:
            await asyncio.sleep(.3)
            async with serve(h.connect,"127.0.0.1",0) as server:
                await h.launch(server.sockets[0].getsockname()[1])
                h.saved["a"] = items(MOUSE)
                await h.change("a",lambda:h.event("a"))
                query = urlencode(dict(actionid="a",uuid=h.message("a","")["action"],
                                       settings=json.dumps(h.saved["a"]),key="0_0"))
                url = (h.path/"inspector/index.html").as_uri()+"?"+query
                proc = await asyncio.create_subprocess_exec(sys.executable,Path(__file__).with_name("webkit.py"),
                                                             url,SHIM,str(h.port),env=env)
                assert await asyncio.wait_for(proc.wait(),18)==0
                await until(lambda: h.saved["a"]["items"][0].get("iconSize")==37)
                await h.stop()
        finally:
            if daemon.returncode is None:
                daemon.terminate()
                await daemon.wait()
    task.cancel()


asyncio.run(main())
