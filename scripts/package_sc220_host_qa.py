"""Build and independently check a host-only engineering ZIP; never publish it."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import zipfile

ROOT = Path(__file__).resolve().parents[1]
JUCE = "2cdfca8feb300fb424002ba2c2751569e5bacb64"
DOCS = {
    "LICENSE": "LICENSE", "COPYRIGHT.md": "COPYRIGHT.md",
    "THIRD_PARTY_NOTICES.md": "THIRD_PARTY_NOTICES.md",
    "LICENSES/JUCE-8.0.14.md": "LICENSES/JUCE-8.0.14.md",
    "LICENSES/Steinberg-ASIO-SDK.txt": "LICENSES/Steinberg-ASIO-SDK.txt",
    "LICENSES/Steinberg-VST3-SDK-MIT.txt": "LICENSES/Steinberg-VST3-SDK-MIT.txt",
    "LICENSES/GPL-3.0-only.txt": "LICENSES/GPL-3.0-only.txt",
    "LICENSES/Plus-Jakarta-Sans-OFL.txt": "assets/fonts/OFL.txt",
    "LICENSES/Inter-OFL.txt": "assets/fonts/INTER_LICENSE.txt",
    "LICENSES/Lucide-ISC.txt": "assets/icons/LUCIDE_LICENSE.txt",
    "HARDWARE-TEST.md": "docs/P24_HARDWARE_ACCEPTANCE.md",
    "analyze_sc220_trace.py": "scripts/analyze_sc220_trace.py",
    "FOSS-PROVENANCE.md": "docs/FOSS_P1_PROVENANCE.md",
    "RELEASE-CANDIDATE.md": "docs/FOSS_RELEASE_CANDIDATE.md",
}
EXE = "SC220 Live.exe"
def sha(data):
    return hashlib.sha256(data).hexdigest()
def git(where, *args):
    return subprocess.check_output(["git", "-C", str(where), *args], text=True).strip()
def verify(path, commit):
    expected = set(DOCS) | {EXE, "BUILD-INFO.json"}
    with zipfile.ZipFile(path) as z:
        names = z.namelist()
        if len(names) != len(expected) or set(names) != expected or z.testzip() is not None:
            raise ValueError("Unexpected, duplicate or corrupt package member")
        if z.read(EXE)[:2] != b"MZ":
            raise ValueError("Not a Windows executable")
        info = json.loads(z.read("BUILD-INFO.json"))
        if info != {"source_commit": commit, "juce_commit": JUCE, "external_plugins": [],
                    "hardware_qualified": False, "owner_authorized_host_candidate": True}:
            raise ValueError("Invalid package provenance")
        for dest, source in DOCS.items():
            if z.read(dest) != (ROOT / source).read_bytes():
                raise ValueError("Notice mismatch: " + dest)
        members = [{"path": n, "bytes": z.getinfo(n).file_size, "sha256": sha(z.read(n))}
                   for n in sorted(names)]
    return {"schema": 1, "commit": commit, "juce_commit": JUCE, "zip": path.name,
            "bytes": path.stat().st_size, "sha256": sha(path.read_bytes()), "members": members,
            "external_plugins": [], "hardware_qualified": False, "owner_authorized_host_candidate": True}

def main():
    p = argparse.ArgumentParser()
    p.add_argument("--build", type=Path, required=True)
    p.add_argument("--output", type=Path, required=True)
    p.add_argument("--receipt", type=Path, required=True)
    p.add_argument("--commit", required=True)
    args = p.parse_args()
    commit = args.commit
    if not re.fullmatch(r"[0-9a-f]{40}", commit) or git(ROOT, "rev-parse", "HEAD") != commit:
        raise ValueError("Exact source checkout required")
    if git(ROOT, "status", "--porcelain", "--untracked-files=no"):
        raise ValueError("Tracked source modifications are not permitted")
    build = args.build.resolve()
    cache = (build / "CMakeCache.txt").read_text(encoding="utf-8")
    if "SC220_BUILD_COMMIT:STRING=" + commit not in cache.splitlines():
        raise ValueError("Build provenance mismatch")
    if git(build / "_deps/juce-src", "rev-parse", "HEAD") != JUCE:
        raise ValueError("Unreviewed JUCE revision")
    exe = build / "SC220Live_artefacts/Release" / EXE
    data = exe.read_bytes()
    if data[:2] != b"MZ":
        raise ValueError("Missing Release Windows executable")
    # The application embeds SC220_BUILD_COMMIT for diagnostics; reject stale binaries.
    if commit.encode() not in data and commit.encode("utf-16-le") not in data:
        raise ValueError("Executable missing exact embedded build commit")
    info = {"source_commit": commit, "juce_commit": JUCE, "external_plugins": [],
            "hardware_qualified": False, "owner_authorized_host_candidate": True}
    if args.output.exists() or args.receipt.exists():
        raise ValueError("Refuse to overwrite an existing package or receipt")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.receipt.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(args.output, "x", compression=zipfile.ZIP_DEFLATED) as z:
        z.writestr(EXE, data)
        for dest, source in DOCS.items():
            z.write(ROOT / source, dest)
        z.writestr("BUILD-INFO.json", json.dumps(info, indent=2) + "\n")
    result = verify(args.output, commit)
    args.receipt.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print("PASS: host-only ZIP integrity, notices, source identity; SHA256:", result["sha256"])

if __name__ == "__main__":
    main()
