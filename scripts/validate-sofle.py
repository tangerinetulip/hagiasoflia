#!/usr/bin/env python3
"""Static checks; optionally pass both generated zephyr/.config files."""
from pathlib import Path
import re, sys
root=Path(__file__).resolve().parents[1]
# Battery policy (2026-12-18) plus Astralis per-key RGB (2026-12-19): stock underglow off, module on.
expected={'CONFIG_ZMK_SLEEP':'y','CONFIG_ZMK_DISPLAY_BLANK_ON_IDLE':'y','CONFIG_ZMK_RGB_UNDERGLOW':'n','CONFIG_ASTRALIS_RGB':'y'}
def settings(path):
    values={}
    for line in path.read_text().splitlines():
        m=re.fullmatch(r'(CONFIG_\w+)=(.*)',line)
        if m: values[m[1]]=m[2]
        m=re.fullmatch(r'# (CONFIG_\w+) is not set',line)
        if m: values[m[1]]='n'
    return values
for path in [root/'config/Sofle.conf', *map(Path,sys.argv[1:])]:
    values=settings(path)
    for k,v in expected.items():
        if values.get(k,'n' if v=='n' and path.name=='.config' else None)!=v: raise SystemExit(f'{path}: {k} expected {v}, got {values.get(k)}')
for side in 'LR':
    values=settings(root/f'boards/shields/Sofle/Sofle_{side}.conf')
    for k,v in expected.items():
        if k in values and values[k]!=v: raise SystemExit(f'{side}: conflicting {k}')
text=(root/'config/Sofle.keymap').read_text()
if '&rgb_ug' in text: raise SystemExit('config/Sofle.keymap still uses &rgb_ug, but stock underglow is disabled')
blocks=re.findall(r'(?<!sensor-)bindings\s*=\s*<(.*?)>;',text,re.S)
assert len(blocks)==5 and all(len(re.findall(r'&\w+',b))==60 for b in blocks)
if sys.argv[1:]:
    if len(sys.argv)!=3: raise SystemExit("Supply BOTH generated .config files: left then right")
    for role,path in zip(("y","n"),map(Path,sys.argv[1:])):
        values=settings(path)
        for k,v in {"CONFIG_ZMK_SPLIT":"y","CONFIG_ZMK_SPLIT_BLE":"y","CONFIG_ZMK_SPLIT_ROLE_CENTRAL":role,"CONFIG_ZMK_DISPLAY":"y","CONFIG_ZMK_DISPLAY_STATUS_SCREEN_CUSTOM":"y","CONFIG_NICE_OLED_ON":"y","CONFIG_ZMK_RGB_UNDERGLOW":"n","CONFIG_ASTRALIS_RGB":"y","CONFIG_SPI":"y","CONFIG_WS2812_STRIP":"y"}.items():
            if values.get(k,"n")!=v: raise SystemExit(f"{path}: {k} expected {v}, got {values.get(k)}")
        if role=="y" and values.get("CONFIG_ZMK_STUDIO_RPC")!="y": raise SystemExit(f"{path}: missing Studio RPC")
    if settings(root/"config/Sofle.conf").get("CONFIG_ASTRALIS_RGB_DIAGNOSTIC")=="y": print("Note: Astralis diagnostic mode is on (colour-coded LED frames, no effect).")
    print("Both supplied compiled Kconfig files match the expected role and power settings.")
else:
    if settings(root/"config/Sofle.conf").get("CONFIG_ASTRALIS_RGB_DIAGNOSTIC")=="y": print("Note: Astralis diagnostic mode is on (colour-coded LED frames, no effect).")
    print("Static checks passed; this is not a firmware build.")
