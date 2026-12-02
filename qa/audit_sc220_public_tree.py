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
    "gitlab-token": rb"\bglpat-[A-Za-z0-9_-]{20,}\b",
    "slack-token": rb"\bxox[baprs]-[A-Za-z0-9-]{20,}\b",
    "stripe-restricted-key": rb"\brk_live_[A-Za-z0-9]{20,}\b",
    "npm-token": rb"\bnpm_[A-Za-z0-9]{36}\b",
    "pypi-token": rb"\bpypi-AgEIcHlwaS5vcmc[A-Za-z0-9_-]{40,}\b",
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
            print("Possible credential:", kind, "(path and value redacted)")
            issues += 1
print(f"Tracked file audit: {scanned} scanned; {issues} findings")
if "--history" in sys.argv:
    # Full-clone reachable objects. Do not expose matching values or locations
    # in public CI logs; investigate privately before rotating affected keys.
    if git("rev-parse", "--is-shallow-repository").strip() != b"false":
        raise RuntimeError("History audit requires a non-shallow clone")
    objects = git("rev-list", "--objects", "--all", "--no-object-names").splitlines()
    obj_input = b"\n".join(objects) + b"\n"
    checked = subprocess.check_output(
        ["git", "-C", str(root), "cat-file", "--batch-check"],
        input=obj_input)
    blobs = []
    metadata = []
    for line in checked.splitlines():
        oid, kind, size = line.split()
        if kind == b"blob":
            blobs.append((oid, int(size)))
        elif kind in (b"commit", b"tag"):
            metadata.append((oid, kind, int(size)))
    hits = dict.fromkeys(compiled, 0)
    # Stream one object at a time; bounded working memory by blob size.
    with subprocess.Popen(["git", "-C", str(root), "cat-file", "--batch"],
                          stdin=subprocess.PIPE, stdout=subprocess.PIPE) as proc:
        for oid, kind, size in [(oid, b"blob", size) for oid, size in blobs] + metadata:
            proc.stdin.write(oid + b"\n")
            proc.stdin.flush()
            header = proc.stdout.readline().split()
            if len(header) != 3 or header[0] != oid or header[1] != kind or int(header[2]) != size:
                raise RuntimeError("Incomplete Git object read")
            data = proc.stdout.read(size)
            if len(data) != size or proc.stdout.read(1) != b"\n":
                raise RuntimeError("Truncated Git object")
            for kind, pattern in compiled.items():
                if pattern.search(data):
                    hits[kind] += 1
        proc.stdin.close()
        if proc.wait() != 0:
            raise RuntimeError("Git object reader failed")
    history_findings = sum(hits.values())
    print(f"Reachable history: {len(blobs)} unique blobs; {len(metadata)} commit/tag objects; {history_findings} pattern findings")
    for kind, count in hits.items():
        if count:
            print(f"  {kind}: {count} matching objects (locations and values withheld)")
    issues += history_findings
sys.exit(1 if issues else 0)
