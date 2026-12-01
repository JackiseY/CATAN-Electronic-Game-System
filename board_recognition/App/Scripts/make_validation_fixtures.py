#!/usr/bin/env python3
"""Rebuild controlled image-coverage fixtures after the native sample run.

Run with the desktop OpenCV environment, from App. This only writes App test
fixtures. The canonical sample is a diagnostic output, not ground-truth accuracy.
"""
from pathlib import Path
import cv2
import numpy as np

root = Path(__file__).resolve().parents[1]
source = cv2.imread(str(root / '.build/native-sample/warped.jpg'))
if source is None:
    raise SystemExit('Run the native sample first to create .build/native-sample/warped.jpg.')
fixtures = root / 'Tests/iOS/Fixtures'
fixtures.mkdir(parents=True, exist_ok=True)
for name, left in [('trim', 65), ('harbor_crop', 140), ('land_crop', 300)]:
    cv2.imwrite(str(fixtures / f'{name}.jpg'), source[:, left:])
blank = np.full_like(source, 230)
cv2.imwrite(str(fixtures / 'blank.jpg'), blank)
points = np.array([[300,117],[800,117],[1050,550],[800,983],[300,983],[50,550]])
cv2.fillConvexPoly(blank, points, (180,90,20))
cv2.imwrite(str(fixtures / 'blue_hex.jpg'), blank)
print('Prepared controlled crop and non-board fixtures under App/Tests/iOS/Fixtures.')
