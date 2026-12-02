#!/usr/bin/env python3
"""Historical port comparison; not part of the standalone iOS regression suite.

Requires the adjacent desktop checkout. Both implementations may have evolved;
this script reports agreement, not recognition accuracy.
"""
import hashlib
import json
import subprocess
import sys
from pathlib import Path

import cv2
import numpy as np

APP = Path(__file__).resolve().parents[1]
DESKTOP = APP.parent
sys.path.insert(0, str(DESKTOP))
from catan_cv.calibration import calibrate
from catan_cv.hex_grid import make_grid
from catan_cv.io_utils import read_image
from catan_cv.number_recognition import NumberRecognizer
from catan_cv.terrain_recognition import TerrainRecognizer, extract_features
from catan_cv.token_detection import detect_token, possible_occlusion

reference_path = DESKTOP / 'testing_images/our_board/board_no_number/1.jpeg'
reference = read_image(reference_path)
_, reference_h, _, _, _ = calibrate(reference)
number_reader = NumberRecognizer(font_paths=[APP/'Vendor/Tinos-Regular.ttf', APP/'Vendor/Tinos-Bold.ttf'])
terrain_reader = TerrainRecognizer()
cases = []
photos = sorted((DESKTOP/'testing_images/our_board/board_no_number').glob('*.jpeg')) + list((DESKTOP/'testing_images/our_board/with_number').glob('*.jpeg'))
for path in photos:
    output = APP/'.build/parity'/path.stem
    subprocess.run([str(APP/'.build/native_runner'), str(path), str(reference_path), str(output)], cwd=APP, check=True, stdout=subprocess.DEVNULL)
    native = json.loads((output/'result.json').read_text())
    warped, h, diagnostics, valid, _ = calibrate(read_image(path), reference=reference, reference_H=reference_h)
    expected = []
    for tile in make_grid():
        token, crop, token_mask = detect_token(warped, tile)
        occlusion, occlusion_mask = possible_occlusion(warped, tile, token)
        features, _ = extract_features(warped, tile, token_mask, occlusion_mask, valid)
        terrain = terrain_reader.recognize(features)
        number, _, _ = number_reader.recognize(crop)
        if occlusion['possible']:
            number['number'] = None
        if terrain['terrain'] == 'desert' and token['status'] == 'not_detected':
            number['number'] = None
        expected.append({'id':tile['tile_id'], 'terrain':terrain['terrain'], 'number':number['number'], 'token':token['status']=='detected'})
    comparisons = list(zip(expected, native['tiles']))
    case = {'image':str(path.relative_to(DESKTOP)), 'native_mode':native['calibration_mode'],
            'terrain_agreement':sum(a['terrain']==b['terrain'] for a,b in comparisons),
            'number_agreement_including_null':sum(a['number']==b['number'] for a,b in comparisons),
            'token_presence_agreement':sum(a['token']==b['token_detected'] for a,b in comparisons),
            'native_accepted_numbers':sum(b['number'] is not None for _,b in comparisons),
            'native_seconds_mac':native['processing_seconds'],
            'differences':[{'id':a['id'],'python':a,'native_terrain':b['terrain'],'native_number':b['number']} for a,b in comparisons if a['terrain']!=b['terrain'] or a['number']!=b['number']]}
    cases.append(case)
    print(path.name, f"terrain {case['terrain_agreement']}/19, number {case['number_agreement_including_null']}/19, accepted {case['native_accepted_numbers']}")
# Manual calibration accepts consistent points and rejects repeated/crossed points.
manual = APP/'.build/manual-corners.json'
from catan_cv.hex_grid import outer_vertices
from catan_cv.board_detection import detect_boundary
points, _, _ = detect_boundary(reference)
manual.write_text(json.dumps(points.tolist()))
subprocess.run([str(APP/'.build/native_runner'),str(reference_path),'-',str(APP/'.build/manual-check'),str(manual)],cwd=APP,check=True,stdout=subprocess.DEVNULL)
manual.write_text(json.dumps([[0,0]]*6))
bad = subprocess.run([str(APP/'.build/native_runner'),str(reference_path),'-',str(APP/'.build/manual-invalid'),str(manual)],cwd=APP,capture_output=True)
assert bad.returncode != 0
blank = APP/'.build/blank.png'; cv2.imwrite(str(blank),np.full((800,800,3),255,np.uint8))
bad = subprocess.run([str(APP/'.build/native_runner'),str(blank),'-',str(APP/'.build/blank-result')],cwd=APP,capture_output=True)
assert bad.returncode != 0
summary = {'interpretation':'Development-image native/Python parity using the same Tinos prototypes; not held-out recognition accuracy or iPhone timing.',
           'python_opencv':cv2.__version__, 'native_opencv':'4.12.0', 'cases':cases,
           'manual_geometry_success':True,'degenerate_manual_rejected':True,'blank_image_rejected':True}
(APP/'.build/parity-summary.json').write_text(json.dumps(summary,indent=2))
