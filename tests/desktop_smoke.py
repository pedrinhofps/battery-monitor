"""Render the real QML scene without a display, hardware or the user's bus."""
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

os.environ.update(QT_QPA_PLATFORM="offscreen", QT_QUICK_BACKEND="software")
with tempfile.TemporaryDirectory() as folder:
    for scenario, theme, locale, size in [
        (None, "system", "en", (780, 400)),
        ("personal", "dark", "pt_BR", (780, 450)),
        ("wired", "light", "en", (780, 450)),
        ("generic", "dark", "pt_BR", (946, 866)),
        ("inputs", "system", "pt_BR", (922, 852)),
        ("mixed", "light", "pt_BR", (480, 710)),
        ("pairs", "dark", "en", (868, 652)),
        ("singleBud", "dark", "pt_BR", (480, 380)),
        ("parts", "light", "pt_BR", (480, 710)),
        ("parts", "dark", "en", (780, 640)),
        ("empty", "dark", "pt_BR", (480, 380)),
        ("stale", "light", "en", (946, 652)),
        ("sleep", "dark", "pt_BR", (480, 710)),
        ("normal", "dark", "pt_BR", (946, 652)),
        ("widget", "light", "pt_BR", (868, 652)),
        ("widget", "dark", "en", (480, 380)),
        ("customize", "dark", "pt_BR", (480, 540)),
        ("settings", "dark", "pt_BR", (480, 540)),
        ("customize", "light", "en", (868, 652)),
        ("notifications", "dark", "pt_BR", (480, 540)),
    ]:
        service = subprocess.Popen([sys.argv[2], scenario]) if scenario else None
        try:
            png = Path(folder) / "window.png"
            result = subprocess.run([sys.argv[1], "--demo", "--page", scenario or "devices", "--theme", theme, "--language", locale,
                "--size", "%dx%d" % size, "--capture", png, "--delay", "380"],
                capture_output=True, text=True, timeout=5)
            assert result.returncode == 0 and "qrc:/ui/" not in result.stderr, result.stderr
            data = png.read_bytes()
            assert data.startswith(b"\x89PNG") and struct.unpack(">II", data[16:24]) == size
            png.unlink()
        finally:
            if service:
                service.terminate()
                service.wait(timeout=2)
