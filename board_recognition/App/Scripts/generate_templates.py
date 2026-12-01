#!/usr/bin/env python3
"""Optional developer asset regeneration; the app ships pre-rendered PNG templates."""
import json
import sys
from pathlib import Path
import cv2

APP = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(APP.parent))
from catan_cv.number_recognition import NumberRecognizer

out = APP / 'Resources/Templates'
out.mkdir(exist_ok=True)
reader = NumberRecognizer(font_paths=[APP/'Vendor/Tinos-Regular.ttf', APP/'Vendor/Tinos-Bold.ttf'])
manifest = []
for i, (number, glyph, font) in enumerate(reader.templates):
    name = f'{number}_{i}.png'
    cv2.imwrite(str(out/name), glyph)
    manifest.append({'number':number, 'file':name, 'font':font})
(out/'manifest.json').write_text(json.dumps(manifest, indent=2))
print(f'Generated {len(manifest)} fixed Tinos glyph prototypes.')
