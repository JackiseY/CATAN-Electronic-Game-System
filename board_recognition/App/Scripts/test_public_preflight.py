#!/usr/bin/env python3
"""Check public-file exclusions and redacted failure behavior with synthetic data."""
from pathlib import Path
import tempfile
import public_preflight as preflight

root = Path(__file__).resolve().parents[1]
(root / '.build').mkdir(exist_ok=True)
for name in ['Resources/GeminiConfig.local.json', '.env',
             'BoardRecognition.xcodeproj/project.pbxproj', 'Vendor/private.swift',
             '.build/draft.json', 'Sources/private.p12']:
    assert not preflight.selected(Path(name)), name
with tempfile.TemporaryDirectory(dir=root / '.build') as directory:
    sample = Path(directory)
    (sample / 'Resources').mkdir()
    (sample / 'Sources').mkdir()
    (sample / 'Resources/GeminiConfig.example.json').write_text('{"api_key":"YOUR_GEMINI_API_KEY"}')
    fake_key = 'AIza' + 'x' * 35
    candidate = sample / 'Sources/Unsafe.swift'
    candidate.write_text(fake_key)
    try:
        preflight.audit(sample)
        raise AssertionError('Credential was accepted')
    except ValueError as error:
        assert fake_key not in str(error) and 'redacted' in str(error)
    candidate.unlink()
    candidate.symlink_to(sample / 'Resources/GeminiConfig.example.json')
    try:
        preflight.audit(sample)
        raise AssertionError('Symlink was accepted')
    except ValueError as error:
        assert 'symbolic link' in str(error)
print('Passed publication exclusions, credential detection/redaction, and symlink rejection.')
