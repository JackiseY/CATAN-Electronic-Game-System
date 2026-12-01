#!/usr/bin/env python3
"""Package the pinned device library and locally built arm64 Simulator library."""
from pathlib import Path
import plistlib
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]
STAGE = ROOT / '.build/opencv-framework-slices'
ORIGINAL = ROOT / 'Vendor/opencv2.framework'
BUILD = ROOT / '.build/opencv-ios-sim'

def run(*args):
    subprocess.run([str(a) for a in args], check=True, cwd=ROOT)

def framework(platform, supported):
    path = STAGE / platform / 'opencv2.framework'
    path.mkdir(parents=True, exist_ok=True)
    headers = path / 'Headers'
    if headers.exists():
        shutil.rmtree(headers)
    shutil.copytree(ORIGINAL / 'Headers', headers)
    with (path / 'Info.plist').open('wb') as output:
        plistlib.dump({
            'CFBundleName': 'OpenCV', 'CFBundleIdentifier': 'org.opencv',
            'CFBundleExecutable': 'opencv2', 'CFBundlePackageType': 'FMWK',
            'CFBundleVersion': '4.12.0', 'CFBundleShortVersionString': '4.12.0',
            'CFBundleSupportedPlatforms': [supported], 'MinimumOSVersion': '17.0'
        }, output)
    privacy = ORIGINAL / 'Resources/PrivacyInfo.xcprivacy'
    if privacy.exists():
        shutil.copyfile(privacy, path / 'PrivacyInfo.xcprivacy')
    return path

device = framework('iphoneos', 'iPhoneOS')
simulator = framework('iphonesimulator', 'iPhoneSimulator')
run('xcrun', 'lipo', ORIGINAL / 'opencv2', '-thin', 'arm64', '-output', device / 'opencv2')
libraries = sorted((BUILD / 'lib').glob('*.a')) + sorted((BUILD / '3rdparty/lib').glob('*.a'))
if not libraries:
    raise SystemExit('Build the arm64 Simulator libraries before packaging.')
run('xcrun', 'libtool', '-static', '-o', simulator / 'opencv2', *libraries)
staged = ROOT / '.build/opencv2.xcframework'
if staged.exists():
    shutil.rmtree(staged)
run('xcodebuild', '-create-xcframework', '-framework', device, '-framework', simulator, '-output', staged)
with (staged / 'Info.plist').open('rb') as source:
    slices = plistlib.load(source)['AvailableLibraries']
assert any(s.get('SupportedPlatformVariant') == 'simulator' and 'arm64' in s['SupportedArchitectures'] for s in slices)
assert any('SupportedPlatformVariant' not in s and 'arm64' in s['SupportedArchitectures'] for s in slices)
output = ROOT / 'Vendor/opencv2.xcframework'
if output.exists():
    shutil.rmtree(output)
shutil.move(staged, output)
print('Packaged arm64 iPhone + arm64 iOS Simulator:', output)
