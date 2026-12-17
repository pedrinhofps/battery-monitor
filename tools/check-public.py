"""Check tracked SVGs, manifests and local links without network access."""
import json
from pathlib import Path
import re
import subprocess
from urllib.parse import unquote, urlsplit
from xml.etree import ElementTree

root = Path(__file__).resolve().parents[1]
files = subprocess.check_output(["git", "ls-files", "-z"], cwd=root).decode().split("\0")[:-1]
for name in files:
    path = root / name
    assert path.is_file() and not path.is_symlink(), name
    if name.endswith(".svg"):
        svg = ElementTree.parse(path).getroot()
        assert svg.tag == "{http://www.w3.org/2000/svg}svg", name
        for node in svg.iter():
            assert not node.tag.endswith("}script")
            for attr, value in node.attrib.items():
                assert not attr.lower().startswith("on")
                if attr.endswith("href"):
                    assert value.startswith("#")
    if name.endswith(".md"):
        for link in re.findall(r'\]\(([^)\s]+)\)|(?:href|src)="([^"]+)"', path.read_text()):
            target = urlsplit(link[0] or link[1])
            if target.scheme:
                continue
            dest = (path.parent / unquote(target.path)).resolve() if target.path else path
            assert dest.is_relative_to(root) and dest.exists(), (name, target.path)
            if target.fragment:
                data = dest.read_text()
                ids = re.findall(r'<a id="([^"]+)"', data)
                ids += [re.sub(r"[^\w -]", "", h.lower()).replace(" ", "-")
                        for h in re.findall(r"^#+ (.+)$", data, re.M)]
                assert unquote(target.fragment) in ids, (name, target.fragment)
version = (root / "VERSION").read_text().strip()
panel = json.loads((root / "plasmoid/metadata.json").read_text().replace("@BATTERY_VERSION@", version))
assert panel["KPlugin"]["Version"] == version
assert json.loads((root / "plugins/taurilanzi/package/manifest.json").read_text())["Version"] == "1.0.0"
print("Checked", len(files), "tracked files")
