"""Regenerate in a scratch directory and require complete, matching pt_BR messages."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

root = Path(__file__).resolve().parents[1]


def messages(path):
    for context in ET.parse(path).iter("context"):
        for message in context.findall("message"):
            yield (context.findtext("name"), message.findtext("source")), message.find("translation")


catalog = dict(messages(root / "translations/pt_BR.ts"))
with tempfile.TemporaryDirectory() as tmp:
    extracted = Path(tmp, "pt_BR.ts")
    subprocess.run([sys.argv[1], *sorted((root / "src/desktop").glob("*.qml")),
                    "-no-obsolete", "-ts", extracted], check=True)
    assert catalog.keys() == dict(messages(extracted)).keys()
for key, translation in catalog.items():
    assert translation.text and not translation.get("type"), key
    assert sorted(re.findall(r"%[1-9n]", key[1])) == sorted(re.findall(r"%[1-9n]", translation.text)), key
