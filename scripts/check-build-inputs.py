#!/usr/bin/env python3
"""Repository preflight (no external Python packages). Does not compile firmware."""
from pathlib import Path
import argparse, re, subprocess
root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--tracked", action="store_true", help="Require all build inputs to be tracked by Git")
args = parser.parse_args()
required = ["zephyr/module.yml", "CMakeLists.txt", "Kconfig", "src/astralis_rgb.c", "src/astralis_effect.c", "include/astralis/effect.h", "include/dt-bindings/astralis/rgb.h", "dts/behaviors/astralis_rgb.dtsi", "dts/bindings/astralis/astralis,reciprocal-rgb.yaml", "dts/bindings/behaviors/astralis,behavior-rgb.yaml", "config/west.yml", "config/Sofle.conf", "config/Sofle.keymap", "build.yaml", ".github/workflows/build.yml", "scripts/validate-sofle.py"]
required += ["boards/shields/Sofle/" + n for n in ("Kconfig.defconfig", "Kconfig.shield", "Sofle-layouts.dtsi", "Sofle.dtsi", "Sofle.keymap", "Sofle.zmk.yml", "Sofle_L.conf", "Sofle_L.overlay", "Sofle_R.conf", "Sofle_R.overlay")]
missing = [n for n in required if not (root / n).is_file() or not (root / n).stat().st_size]
if missing:
    raise SystemExit("Missing/empty files: " + ", ".join(missing))
if args.tracked:
    tracked = set(subprocess.check_output(["git", "ls-files"], cwd=root, text=True).splitlines())
    if set(required) - tracked:
        raise SystemExit("Untracked files: " + ", ".join(sorted(set(required) - tracked)))
def require(ok, msg):
    if not ok: raise SystemExit(msg)
def read(name): return (root / name).read_text()
require(re.search(r"(?m)^\s*board_root:\s*\.\s*$", read("zephyr/module.yml")), "Module missing board_root: .")
manifest = read("config/west.yml")
for pattern in (r"(?m)^\s*- name: zmk\s*$",r"(?m)^\s*- name: zmk-nice-oled\s*$",r"(?m)^\s*import: app/west.yml\s*$",r"(?m)^\s*path: config\s*$"):
    require(re.search(pattern, manifest), "Missing expected OLED manifest entry: " + pattern)
shield_dir = root / "boards/shields/Sofle"
for side in "LR":
    require(f"shields_list_contains,Sofle_{side})" in (shield_dir / "Kconfig.shield").read_text(), f"Wrong shield registration {side}")
    require(re.search(rf"(?m)^\s*shield:\s*Sofle_{side} nice_oled\s*$", read("build.yaml")), f"Missing OLED build target {side}")
    require('#include "Sofle.dtsi"' in (shield_dir / f"Sofle_{side}.overlay").read_text(), f"Missing local DTS include {side}")
require('#include "Sofle-layouts.dtsi"' in (shield_dir / "Sofle.dtsi").read_text(), "Missing physical layout include")
require(read("config/Sofle.keymap") == (shield_dir / "Sofle.keymap").read_text(), "User and fallback keymaps differ; sync deliberately before building")
print("Repository preflight passed (local inputs only; west/Zephyr still required).")
