"""Package only the runtime and inspector, with stable ZIP metadata."""
import hashlib
import json
import stat
import zipfile
from pathlib import Path

plugin = Path(__file__).resolve().parents[1]
root = plugin.parents[1]
package = plugin / "package"
manifest = json.loads((package / "manifest.json").read_text())
output = root / "dist/taurilanzi"
output.mkdir(parents=True, exist_ok=True)
archive = output / f"BatteryMonitor-{manifest['Version']}.zip"
binary = root / "build/plugin" / manifest["CodePathLin"]
files = ["manifest.json", "assets/device.svg", "assets/dashboard.svg",
         "inspector/index.html", "inspector/style.css", "inspector/editor.js", "inspector/images.js", "inspector/colors.js"]
solid = {f"assets/solid/{file.name}": file for file in sorted((root/"src/solid/icons").glob("*.svg"))}
assert len(solid) == 8
notices = {str(path.relative_to(root)): path for path in [
    root/"LICENSE", root/"THIRD_PARTY_NOTICES.md",
    *sorted((root/"docs/licenses").glob("*")), *sorted((root/"docs").glob("LICENSE-*.txt"))]}
solid.update(notices)
files.extend(solid)
with zipfile.ZipFile(archive, "w") as z:
    for name in files + [binary.name]:
        native = name == binary.name
        info = zipfile.ZipInfo(manifest["UUID"] + ".sdPlugin/" + name)
        info.create_system = 3
        info.external_attr = (stat.S_IFREG | (0o755 if native else 0o644)) << 16
        z.writestr(info, (binary if native else solid.get(name, package / name)).read_bytes(), zipfile.ZIP_DEFLATED)
checksum = hashlib.sha256(archive.read_bytes()).hexdigest()
archive.with_suffix(".zip.sha256").write_text(f"{checksum}  {archive.name}\n")
print(checksum, archive)
