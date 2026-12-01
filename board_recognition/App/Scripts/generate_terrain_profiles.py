#!/usr/bin/env python3
"""Rebuild appearance exemplars from the eight original empty-board captures.

Requires .build/native_runner and an existing v2 terrain_profiles.json (the
checked-in file bootstraps classification; extracted features do not depend on
predicted terrain). No numbered target image or target inventory is consulted.
Labels were visually reviewed by the developer assistant, not independently
verified by the user. These eight captures are calibration data, not test data.
"""
import hashlib
import json
import subprocess
from pathlib import Path

APP = Path(__file__).resolve().parents[1]
LABELS = (['mountains'] * 3 + ['forest'] * 4 + ['pasture'] * 3 +
          ['desert', 'pasture'] + ['fields'] * 3 + ['hills', 'fields', 'hills', 'hills'])

def main():
    path=APP/'Resources/terrain_profiles.json'
    config=json.loads(path.read_text())
    appearances={name:[] for name in config['profiles']}
    sources=[]; labels={}
    for image in sorted((APP.parent/'testing_images/our_board/board_no_number').glob('*.jpeg')):
        output=APP/'.build/robustness/profile_sources'/image.stem
        subprocess.run([str(APP/'.build/native_runner'),str(image),'-',str(output)],cwd=APP,check=True)
        tiles=json.loads((output/'result.json').read_text())['tiles']
        if len(tiles)!=19:raise RuntimeError('Reference must have 19 tiles.')
        for tile,name in zip(tiles,LABELS):
            if tile['sampled_pixels']<500:raise RuntimeError('Reference region has insufficient pixels.')
            appearances[name].append(tile['appearance'])
            labels[tile['tile_id']]=name
        sources.append({'path':str(image.relative_to(APP.parent)), 'sha256':hashlib.sha256(image.read_bytes()).hexdigest()})
    if len(sources)!=8:raise RuntimeError('Expected eight original calibration captures; review additions before changing the library.')
    config.update(version=2, verified_labels=False,
                  provenance='Appearance exemplars visually annotated by the developer assistant on eight original empty-board calibration captures. Not independently user-verified. Numbered images are not exemplars. Legacy raw HSV prototypes retained only for compatibility.',
                  appearance_feature_names=['normalized_hue','normalized_saturation_median','normalized_value_median','value_stddev','value_p90_minus_p10'],
                  appearance_scales=[5,140,100,10,25],appearance_profiles=appearances,
                  calibration_sources=sources,reference_labels=labels)
    config.pop('reference_image',None);config.pop('reference_sha256',None)
    path.write_text(json.dumps(config,indent=2)+'\n')
    print('Wrote 152 terrain appearance exemplars from eight calibration captures.')

if __name__=='__main__':main()
