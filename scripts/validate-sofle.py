#!/usr/bin/env python3
"""Static checks; optionally pass both generated zephyr/.config files."""
from pathlib import Path
import re, sys
root=Path(__file__).resolve().parents[1]
expected={'CONFIG_ZMK_SLEEP':'n','CONFIG_ZMK_RGB_UNDERGLOW_AUTO_OFF_IDLE':'n','CONFIG_ZMK_RGB_UNDERGLOW_AUTO_OFF_USB':'n','CONFIG_ZMK_DISPLAY_BLANK_ON_IDLE':'y'}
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
blocks=re.findall(r'(?<!sensor-)bindings\s*=\s*<(.*?)>;',text,re.S)
assert len(blocks)==5 and all(len(re.findall(r'&\w+',b))==60 for b in blocks)
print('Static checks passed; this is not a firmware build.')
