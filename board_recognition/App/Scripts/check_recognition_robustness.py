#!/usr/bin/env python3
"""Development regression, not an independent accuracy benchmark.

Visual labels cover the bundled number5 layout.
The assistant inspected the photos; the user has not independently approved
these machine-readable labels. Synthetic variants are correlated with number5.
No target label is read by CVCore; labels are only used here for evaluation.
"""
import json
import subprocess
from pathlib import Path
import cv2
import numpy as np

APP = Path(__file__).resolve().parents[1]
OUT = APP / '.build/robustness'
PHOTO = APP / 'Tests/iOS/Fixtures'
TERRAIN1 = ['mountains']*3+['forest']*4+['pasture']*3+['desert','pasture']+['fields']*3+['hills','fields','hills','hills']
NUMBER1 = [5,9,11,10,12,4,9,6,6,8,None,10,3,5,2,8,4,11,3]
TERRAIN5 = ['hills','mountains','pasture','mountains','fields','fields','forest','pasture','forest','hills','desert','pasture','fields','mountains','fields','forest','forest','pasture','hills']
NUMBER5 = [4,3,6,9,10,8,11,11,8,2,None,6,4,5,3,9,10,5,12]

def run(name, image, terrains=None, numbers=None, baseline=False):
    folder=OUT / ('regression_before' if baseline else 'regression') / name
    runner=OUT/'baseline_runner' if baseline else APP/'.build/native_runner'
    process=subprocess.run([str(runner),str(image),'-',str(folder)],cwd=APP,capture_output=True,text=True)
    if process.returncode:
        return {'name':name,'rejected':process.stderr.strip()}
    result=json.loads((folder/'result.json').read_text())
    tiles=result['tiles']
    summary={'name':name,'mode':result['calibration_mode'],'accepted_numbers':sum(t['number'] is not None for t in tiles), 'seconds':result['processing_seconds']}
    if terrains is not None:
        summary['terrain_correct']=sum(t['terrain']==label for t,label in zip(tiles,terrains))
        summary['terrain_errors']=[{'tile':t['tile_id'],'expected':label,'actual':t['terrain']} for t,label in zip(tiles,terrains) if t['terrain']!=label]
    if numbers is not None:
        summary['visible_numbers_correct']=sum(t['number']==label for t,label in zip(tiles,numbers) if label is not None)
        summary['wrong_accepted_numbers']=[{'tile':t['tile_id'],'expected':label,'actual':t['number']} for t,label in zip(tiles,numbers) if t['number'] is not None and t['number']!=label]
    print(json.dumps(summary),flush=True)
    return summary

def main():
    OUT.mkdir(parents=True,exist_ok=True)
    records=[]; before=[]
    # Only committed App fixtures are required; no desktop checkout or old
    # baseline runner participates in the public regression suite.
    cases=[('number5',PHOTO/'number5.jpg',TERRAIN5,NUMBER5)]
    for name,path,terrains,numbers in cases:
        records.append(run(name,path,terrains,numbers))
    source=cv2.imread(str(PHOTO/'number5.jpg'))
    source=cv2.resize(source,None,fx=2000/max(source.shape[:2]),fy=2000/max(source.shape[:2]))
    def clipped(x):return np.clip(x,0,255).astype('uint8')
    variants={
        'dim':clipped(source*.65),
        'bright':clipped(source*1.1+8),
        'warm':clipped(source*np.array([.85,1,1.1])),
        'cool':clipped(source*np.array([1.1,1,.85])),
        'shadow':clipped(source*np.linspace(.6,1,source.shape[1])[None,:,None]),
        'small_1600':cv2.resize(source,None,fx=.8,fy=.8),
        'small_1000':cv2.resize(source,None,fx=.5,fy=.5),
        'blur':cv2.GaussianBlur(source,(5,5),.9),
        'jpeg_55':source,
    }
    for name,image in variants.items():
        path=OUT/(name+'.jpg');cv2.imwrite(str(path),image,[cv2.IMWRITE_JPEG_QUALITY,55 if name=='jpeg_55' else 95])
        records.append(run(name,path,TERRAIN5,NUMBER5))
    summary={'interpretation':__doc__,'after':records}
    (OUT/'summary.json').write_text(json.dumps(summary,indent=2)+'\n')
    primary=records[:len(cases)]
    assert all(r.get('terrain_correct')==19 and r.get('visible_numbers_correct')==18 and not r.get('wrong_accepted_numbers') for r in primary), 'Original/prepared photos regressed; inspect summary.json.'
    assert all(not r.get('rejected') for r in records), 'A supported stress case was rejected.'
    assert all(r.get('terrain_correct', 0) >= 18 and r.get('visible_numbers_correct', 0) >= 14 for r in records), 'Stress regression exceeded the recorded development tolerance.'
    assert all(not r.get('wrong_accepted_numbers') for r in records), 'A wrong number was accepted.'

if __name__=='__main__':main()
