#!/usr/bin/env python3
"""Compare each binding to the original Studio export using explicit HID/behavior encodings."""
from pathlib import Path
import json, re, string
root = Path(__file__).resolve().parents[1]
ref = json.loads((root / "docs/studio-bindings-reference.json").read_text())
# USB HID keyboard page 0x07, consumer page 0x0c; ZMK encodes LS in high byte (0x02).
keys = {c: 0x70004+i for i,c in enumerate(string.ascii_uppercase)}
keys.update({"N"+c: 0x7001e+i for i,c in enumerate("1234567890")})
keys.update({"F"+str(i): 0x70039+i for i in range(1,13)})
for name, usage in zip("RET ESC BSPC TAB SPACE MINUS EQUAL LBKT RBKT BSLH SEMI SQT GRAVE COMMA DOT FSLH CLCK PSCRN INS HOME PG_UP DEL END PG_DN RIGHT LEFT DOWN UP K_CMENU K_UNDO K_CUT K_COPY K_PASTE LCTRL LSHFT LALT LGUI RCTRL RALT RGUI".split(), [0x28,0x29,0x2a,0x2b,0x2c,0x2d,0x2e,0x2f,0x30,0x31,0x33,0x34,0x35,0x36,0x37,0x38,0x39,0x46,0x49,0x4a,0x4b,0x4c,0x4d,0x4e,0x4f,0x50,0x51,0x52,0x65,0x7a,0x7b,0x7c,0x7d,0xe0,0xe1,0xe2,0xe3,0xe4,0xe6,0xe7]):
    keys[name] = 0x70000 | usage
for name, base in zip("EXCL AT HASH DLLR PRCNT CARET AMPS ASTRK LPAR RPAR PLUS LBRC RBRC PIPE COLON".split(), "N1 N2 N3 N4 N5 N6 N7 N8 N9 N0 EQUAL LBKT RBKT BSLH SEMI".split()):
    keys[name] = keys[base] | 0x02000000
keys["C_MUTE"] = 0x0c00e2
layers = {"QWERTY":0,"DVORAK":1,"LOWER":2,"RAISE":3,"ADJUST":4}
rgb = {"RGB_TOG":0,"RGB_HUI":3,"RGB_HUD":4,"RGB_SAI":5,"RGB_SAD":6,"RGB_BRI":7,"RGB_BRD":8,"RGB_EFF":11}
def encode(binding):
    name,*a = binding.split()
    if name == "&kp": return [3,keys[a[0]],0]
    if name == "&mo": return [7,layers[a[0]],0]
    if name == "&to": return [15,layers[a[0]],0]
    if name == "&rgb_ug": return [20,rgb[a[0]],0]
    if name == "&bt": return [17,0,0] if a == ["BT_CLR"] else [17,3,int(a[1])]
    if name == "&ext_power" and a == ["EP_TOG"]: return [18,2,0]
    if name == "&none" and not a: return [19,0,0]
    if name == "&trans" and not a: return [22,0,0]
    raise ValueError(binding)
text=(root/"config/Sofle.keymap").read_text()
blocks=re.findall(r"(?<!sensor-)bindings\s*=\s*<(.*?)>;",text,re.S)
names=re.findall(r'display-name\s*=\s*"([^"]+)"',text)
if names != ref["layers"] or len(blocks) != 5: raise SystemExit("Layer layout changed")
actual=[]
for i,b in enumerate(blocks):
    bindings=[x.strip() for x in re.findall(r"&\w+[^&]*",b)]
    if len(bindings)!=60: raise SystemExit(f"Layer {i}: {len(bindings)} positions")
    actual.extend(encode(x) for x in bindings)
errors=[(i//60,i%60,a,e) for i,(a,e) in enumerate(zip(actual,ref["bindings"])) if a!=e]
if len(actual)!=len(ref["bindings"]) or errors: raise SystemExit(f"Numeric mismatches: {errors}")
print("300/300 Studio bindings match behavior IDs and both parameters (static numeric audit).")
