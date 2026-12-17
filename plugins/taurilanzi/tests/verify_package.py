"""Validate the public ZIP, shared libraries and installed assets offline."""
from pathlib import Path
import hashlib
import json
import stat
import subprocess
from zipfile import ZipFile

root = Path(__file__).resolve().parents[3]
dist = root / "dist/taurilanzi"
uuid = "io.github.pedrinhofps.batterymonitor"
prefix = uuid + ".sdPlugin/"
for version in ["1.0.0"]:
    path = dist / f"BatteryMonitor-{version}.zip"
    digest = hashlib.sha256(path.read_bytes()).hexdigest()
    assert path.with_suffix(".zip.sha256").read_text().split() == [digest, path.name]
    with ZipFile(path) as z:
        assert z.testzip() is None
        manifest = json.loads(z.read(prefix+"manifest.json"))
        assert manifest["UUID"] == uuid and manifest["Version"] == version
        assert manifest["SDKVersion"] == 2 and manifest["CodePathLin"] == "battery-keys"
        assert len(manifest["Actions"]) == 2
        for action in manifest["Actions"]:
            assert action["Controllers"] == ["Keypad"] and action["Devices"] == ["D200","D200X"]
            for icon in [action["Icon"],action["States"][0]["Image"]]:
                assert prefix+icon in z.namelist()
        for entry in z.infolist():
            assert entry.filename.startswith(prefix) and ".." not in entry.filename
            mode = entry.external_attr >> 16
            assert stat.S_ISREG(mode)
            assert stat.S_IMODE(mode) == (0o755 if entry.filename==prefix+"battery-keys" else 0o644)
        binary = root / "build/plugin/battery-keys"
        assert z.read(prefix+"battery-keys") == binary.read_bytes()
        assert binary.read_bytes().startswith(b"\x7fELF")
        dependencies = subprocess.check_output(["ldd",binary],text=True)
        assert "not found" not in dependencies and "battery-monitor" not in dependencies
        for lib in ("Qt6Gui","Qt6DBus","Qt6WebSockets","Qt6Svg"):
            assert lib in dependencies
        assert len(z.namelist()) == 26
        for name in z.namelist():
            if name.startswith(prefix+"assets/solid/"):
                svg = (root/"src/solid/icons"/Path(name).name).read_bytes()
                assert z.read(name) == svg and svg in binary.read_bytes()
            elif name.startswith(prefix+"docs/") or name[len(prefix):] in ("LICENSE","THIRD_PARTY_NOTICES.md"):
                assert z.read(name) == (root/name[len(prefix):]).read_bytes()
            elif name != prefix+"battery-keys":
                assert z.read(name) == (root/"plugins/taurilanzi/package"/name[len(prefix):]).read_bytes()
        print(version,len(z.namelist()),path.stat().st_size,digest)
