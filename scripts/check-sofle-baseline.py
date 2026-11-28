#!/usr/bin/env python3
"""Run from fork root after extraction; compares committed files, not overlay."""
import json, subprocess, sys
from pathlib import Path
root=Path(__file__).resolve().parents[1]
base=json.loads((root/'docs/sofle-baseline.json').read_text())
failed=False
for path, expected in base.items():
    result=subprocess.run(['git','rev-parse','HEAD:'+path],cwd=root,text=True,capture_output=True)
    good=result.returncode==0 and result.stdout.strip()==expected
    print(('OK ' if good else 'DIFF ')+path)
    failed |= not good
sys.exit(int(failed))
