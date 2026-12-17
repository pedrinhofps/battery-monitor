"""Check project rules without installing, triggering or changing the system."""
from pathlib import Path
import shutil
import subprocess

root = Path(__file__).resolve().parents[1] / "packaging" / "udev"
rules = {
    "x1-pro-max": ("373b", "1017", "0218", "01", "X1_PRO_MAX"),
    "r1-se-plus": ("3554", "f58f", "0315", "01", "R1_SE_PLUS"),
    "atk": ("373b", "12cc", "0503", "01", "ATK_RECEIVER"),
    "atk-wired": ("373b", "128a", "0520", "01", "ATK_WIRED"),
    "mchose": ("3837", "6011", "", "03", "MCHOSE_RECEIVER"),
}
paths = sorted(root.rglob("*.rules"))
assert len(paths) == len(rules)
for name, (vid, pid, rev, interface, marker) in rules.items():
    folder = root / "experimental" if name in ("x1-pro-max", "r1-se-plus") else root
    file = folder / f"72-battery-monitor-{name}.rules"
    assert "71-seat.rules" < file.name < "73-seat-late.rules"
    prefix = 'ACTION!="remove", SUBSYSTEM=="hidraw", '
    flag = f'ENV{{.BATTERY_MONITOR_{marker}}}'
    identity = f'SUBSYSTEMS=="usb", ATTRS{{idVendor}}=="{vid}", ATTRS{{idProduct}}=="{pid}", '
    if rev:
        identity += f'ATTRS{{bcdDevice}}=="{rev}", '
    assert file.read_text().splitlines() == [
        prefix + identity + flag + '="1"',
        prefix + flag + f'=="1", SUBSYSTEMS=="usb", ATTRS{{bInterfaceNumber}}=="{interface}", TAG+="uaccess"',
    ]
if shutil.which("udevadm") and "verify" in subprocess.check_output(["udevadm", "--help"], text=True):
    subprocess.run(["udevadm", "verify", *paths], check=True)
