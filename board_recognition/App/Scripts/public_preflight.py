#!/usr/bin/env python3
"""Validate the App-only publication allowlist without staging or pushing files.

Writes file paths and SHA-256 digests, never credential values. This is a local
release check, not a substitute for reviewing the final Git diff/history.
"""
import hashlib
import json
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
DOCS = {'.gitignore', 'README.md', 'GEMINI_SETUP.md', 'MLLM_CALIBRATION.md',
        'PUBLIC_RELEASE.md', 'AUDIT_REPORT.md', 'requirements-dev.txt', 'ROBUSTNESS_VERIFICATION.md',
        'SIMULATOR.md', 'UI_DESIGN.md', 'PROVIDER_ASSETS.md', 'VERIFICATION.md',
        'PHASE2_VERIFICATION.md', 'PHASE3_VERIFICATION.md'}
DIRECTORIES = {'Sources', 'Scripts', 'Assets.xcassets', 'CI'}
RESOURCES = {'reference_board.jpeg', 'sample_board.jpeg', 'terrain_profiles.json',
             'Tinos-LICENSE.txt', 'OpenCV-LICENSE.txt', 'GeminiConfig.example.json'}
SECRET_PATTERNS = [
    rb'AIza[0-9A-Za-z_-]{30,}',
    rb'gh[pousr]_[0-9A-Za-z]{30,}',
    rb'github_pat_[0-9A-Za-z_]{30,}',
    rb'-----BEGIN (?:RSA |EC |OPENSSH )?PRIVATE KEY-----',
]

def selected(path):
    parts = path.parts
    if any(part.startswith('.') and part != '.gitignore' for part in parts):
        return False
    if any(part == '__pycache__' or part.endswith(('.local.json', '.local.xcconfig', '.pyc')) for part in parts):
        return False
    if len(parts) == 1:
        return path.name in DOCS
    extensions = {'Sources': {'.swift', '.mm', '.cpp', '.h', '.hpp'},
                  'Scripts': {'.sh', '.py', '.swift'},
                  'Assets.xcassets': {'.json', '.png', '.jpeg', '.jpg', '.pdf', '.svg'},
                  'CI': {'.yml', '.yaml'}}
    if parts[0] in DIRECTORIES:
        return path.suffix in extensions[parts[0]]
    if parts[0] == 'Resources':
        return (len(parts) == 2 and path.name in RESOURCES) or (len(parts) == 3 and parts[1] == 'Templates' and (path.suffix == '.png' or path.name == 'manifest.json'))
    if parts[0] == 'Tests':
        return path.suffix in {'.swift', '.mm', '.jpg'}
    return False

def audit(root=ROOT):
    files = []
    errors = []
    # Visit only reviewed roots, never private build caches or local secret files.
    candidates = [root / name for name in DOCS]
    for name in DIRECTORIES | {'Resources', 'Tests'}:
        candidates.extend((root / name).rglob('*'))
    for path in sorted(candidates):
        relative = path.relative_to(root)
        if not selected(relative):
            continue
        if path.is_symlink():
            errors.append(f'{relative}: symbolic link is not allowed'); continue
        if not path.is_file():
            continue
        data = path.read_bytes()
        if any(re.search(pattern, data) for pattern in SECRET_PATTERNS):
            errors.append(f'{relative}: credential-like content detected (value redacted)')
        if len(data) > 50 * 1024 * 1024:
            errors.append(f'{relative}: exceeds the 50 MiB publication limit')
        files.append({'path': str(relative), 'bytes': len(data), 'sha256': hashlib.sha256(data).hexdigest()})
    example = json.loads((root / 'Resources/GeminiConfig.example.json').read_text())
    if example.get('api_key') not in ('', 'YOUR_GEMINI_API_KEY'):
        errors.append('Resources/GeminiConfig.example.json: must contain a placeholder only')
    if errors:
        raise ValueError('\n'.join(errors))
    return files

if __name__ == '__main__':
    try:
        files = audit()
        output = ROOT / '.build/publication-manifest.json'
        output.parent.mkdir(parents=True, exist_ok=True)
        output.write_text(json.dumps({'files': files}, indent=2) + '\n')
        print(f'Public preflight passed: {len(files)} files, {sum(f["bytes"] for f in files):,} bytes. No files staged or uploaded.')
        print('Manifest: .build/publication-manifest.json')
    except (ValueError, OSError) as error:
        print(str(error), file=sys.stderr)
        sys.exit(1)
