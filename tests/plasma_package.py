"""Verify the staged package and Plasma settings schema without touching the session."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

tool, package = sys.argv[1:]
with tempfile.TemporaryDirectory() as folder:
    env = dict(os.environ, XDG_DATA_HOME=folder, XDG_CONFIG_HOME=folder, XDG_CACHE_HOME=folder)
    plugin = "org.batterymonitor.panel"
    for args in [("-i", package), ("-s", plugin)]:
        subprocess.run([tool, "-t", "Plasma/Applet", *args], env=env, check=True)
    path = Path(folder, "plasma/plasmoids", plugin)
    metadata = json.loads((path / "metadata.json").read_text())
    assert metadata["KPlugin"]["Id"] == plugin and metadata["X-Plasma-API-Minimum-Version"] == "6.0"
    contents = path / "contents"
    for file in ["ui/main.qml", "ui/Glyph.qml", "bridge/libbatterybridge.so", "config/config.qml"]:
        assert (contents / file).is_file()
    schema = ET.parse(contents / "config/main.xml")
    fields = {entry.get("name"): entry.get("type") for entry in schema.findall(".//{*}entry")}
    assert fields["customOrder"] == fields["selectedIds"] == "StringList"
    config = (contents / "ui/ConfigGeneral.qml").read_text()
    for name in fields:
        assert "cfg_" + name in config
