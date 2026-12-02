#!/usr/bin/env python3
"""Regress manual grid alignment independently of frame-artwork matching."""
import json
import math
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT / '.build/manual-regression'
OUTPUT.mkdir(parents=True, exist_ok=True)
# The existing sample run produces a known canonical grid without a manual fit.
source = ROOT / '.build/native-sample/warped.jpg'
assert source.exists(), 'Run Scripts/run_checks.sh first.'
for name, shift, offset, expected in [
    ('canonical', 0, 0, True),
    ('translated', 70, 0, False),
    ('edge_midpoints', 0, 30, False),
]:
    radius = 430 if offset else 500
    corners = [[550 + radius * math.cos(math.radians(a + offset)) + shift,
                550 + radius * math.sin(math.radians(a + offset))]
               for a in [240, 300, 0, 60, 120, 180]]
    path = OUTPUT / (name + '.json')
    path.write_text(json.dumps(corners))
    result = subprocess.run([str(ROOT / '.build/native_runner'), str(source), '-',
                             str(OUTPUT / name), str(path), '--no-frame'], cwd=ROOT,
                            capture_output=True, text=True)
    assert (result.returncode == 0) == expected, (name, result.stdout, result.stderr)
    if not expected:
        assert 'does not align the land hexes' in result.stderr, result.stderr
    print(name + ': ' + ('aligned grid accepted' if expected else 'misaligned grid rejected'))
