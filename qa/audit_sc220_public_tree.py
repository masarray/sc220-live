#!/usr/bin/env python3
"""Redacted high-confidence credential audit; no network, no secret values."""
import pathlib
import re
import subprocess
import sys

root = pathlib.Path(__file__).resolve().parents[1]
def git(*args):
    return subprocess.check_output(["git", "-C", str(root), *args])
patterns = {
    "private-key": rb"-----BEGIN (?:RSA |EC |OPENSSH |DSA |ENCRYPTED )?PRIVATE KEY-----",
    "github-token": rb"\b(?:gh[pousr]_[A-Za-z0-9]{30,}|github_pat_[A-Za-z0-9_]{50,})\b",
    "aws-access-key": rb"\b(?:AKIA|ASIA)[A-Z0-9]{16}\b",
    "payment-key": rb"\b(?:sk_live_[A-Za-z0-9]{20,}|(?:Mid-server|SB-Mid-server)-[A-Za-z0-9_-]{15,})\b",
    "api-key": rb"\b(?:AIza[A-Za-z0-9_-]{35}|sk-(?:proj-)?[A-Za-z0-9_-]{24,})\b",
    "credential-url": rb"https?://[^/\s:@]+:[^/\s@]+@",
}
compiled = {name: re.compile(pattern) for name, pattern in patterns.items()}
files = git("ls-files", "-z").decode("utf-8", "surrogateescape").split("\0")
issues = 0
scanned = 0
for name in files:
    if not name:
        continue
    path = root / name
    if name in (".gitmodules", "ASKP_AUTHORITY.lock") or name.startswith("third_party/askp-engine-v0.5.19/"):
        print("Legacy private dependency:", name)
        issues += 1
    if not path.is_file() or path.is_symlink():
        print("Unscanned tracked non-file:", name)
        issues += 1
        continue
    data = path.read_bytes()
    scanned += 1
    for kind, pattern in compiled.items():
        if pattern.search(data):
            print("Possible credential:", name, kind, "(value redacted)")
            issues += 1
print(f"Tracked file audit: {scanned} scanned; {issues} findings")
sys.exit(1 if issues else 0)
