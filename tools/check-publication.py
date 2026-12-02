#!/usr/bin/env python3
"""Check Git-index blobs, never local ignored credentials or secret values.

Run after staging. CI's checkout index contains the committed release tree.
This catches common credentials/artifacts; it does not prove absence of secrets.
"""
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
PATTERNS = [
    rb"AIza[0-9A-Za-z_-]{30,}",
    rb"gh[pousr]_[0-9A-Za-z]{30,}",
    rb"github_pat_[0-9A-Za-z_]{30,}",
    rb"sk-(?:proj-|ant-)?[A-Za-z0-9_-]{24,}",
    rb"AKIA[0-9A-Z]{16}",
    rb"-----BEGIN (?:RSA |EC |OPENSSH )?PRIVATE KEY-----",
]
FORBIDDEN_DIRS = {".venv", "__pycache__", "managed_components", "Vendor", "DerivedData", ".build", "build", "xcuserdata"}

def git(*args):
    return subprocess.check_output(["git", "-C", str(ROOT), *args])

def main():
    entries = git("ls-files", "--stage", "-z").split(b"\0")
    errors = []
    count = 0
    total = 0
    for entry in filter(None, entries):
        metadata, raw_path = entry.split(b"\t", 1)
        mode, oid, stage = metadata.split()
        path = raw_path.decode()
        p = pathlib.PurePosixPath(path)
        if stage != b"0" or mode not in (b"100644", b"100755"):
            errors.append(f"{path}: unresolved entry, symlink or submodule"); continue
        if (set(p.parts) & FORBIDDEN_DIRS or
            (p.name.startswith(".env") and p.name != ".env.example") or
            p.name.endswith((".local.json", ".local.xcconfig", ".p8", ".p12", ".pem", ".mobileprovision", ".ipa", ".before-fix"))):
            errors.append(f"{path}: local credential/artifact path")
        data = git("cat-file", "blob", oid.decode())
        count += 1
        total += len(data)
        if len(data) > 50 * 1024 * 1024:
            errors.append(f"{path}: file exceeds 50 MiB")
        if any(re.search(pattern, data) for pattern in PATTERNS):
            errors.append(f"{path}: credential-like content (value redacted)")
    if not count:
        errors.append("No tracked files in index")
    if errors:
        print("\n".join(errors), file=sys.stderr)
        return 1
    print(f"Publication check passed: {count} indexed files, {total:,} bytes; no detected credential patterns or excluded paths.")
    return 0

if __name__ == "__main__":
    sys.exit(main())
