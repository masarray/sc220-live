"""Fail-closed portable preview ZIP boundary and integrity receipt."""
import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import stat
import zipfile

PLUGINS = ("ArSonKuPik", "ArSonEQ", "ArSonComp", "ArSonVerb")
def verify(path, commit):
    if not re.fullmatch(r"[0-9a-f]{40}", commit):
        raise ValueError("expected full source SHA")
    with zipfile.ZipFile(path) as z:
        for info in z.infolist():
            p = PurePosixPath(info.filename)
            if p.is_absolute() or ".." in p.parts or "\\" in info.filename or ":" in info.filename:
                raise ValueError("unsafe ZIP path: " + info.filename)
            if stat.S_ISLNK(info.external_attr >> 16):
                raise ValueError("unexpected ZIP symlink: " + info.filename)
        names = [n for n in z.namelist() if not n.endswith("/")]
        lower = [n.casefold() for n in names]
        if len(set(lower)) != len(lower):
            raise ValueError("duplicate case-insensitive ZIP path")
        for n in names:
            p = PurePosixPath(n)
            if p.is_absolute() or ".." in p.parts or "\\" in n or ":" in n:
                raise ValueError("unsafe ZIP path: " + n)
            if p.suffix.lower() in {".pdb", ".obj", ".cpp", ".h", ".pem", ".key", ".pfx", ".env"}:
                raise ValueError("unexpected source/debug/secret material: " + n)
        exe = [n for n in names if "/" not in n and n.lower().endswith(".exe")]
        if len(exe) != 1 or z.read(exe[0])[:2] != b"MZ":
            raise ValueError("expected one Windows executable")
        for plugin in PLUGINS:
            prefix = "Plugins/" + plugin + ".vst3"
            binaries = [n for n in names if n == prefix or
                        (n.startswith(prefix + "/") and n.lower().endswith(".vst3"))]
            if not any(z.read(n)[:2] == b"MZ" for n in binaries):
                raise ValueError("missing Windows VST3 binary: " + plugin)
        # Restrict package root to the executable, documentation and four
        # known plugin packages; never distribute arbitrary build output.
        docs = {"BUILD-INFO.txt", "THIRD_PARTY_NOTICES.md", "HARDWARE-TEST.md", "analyze_sc220_trace.py"}
        licenses = {"Plugins/" + p + "-AGPL-3.0.txt" for p in PLUGINS[1:]}
        provenance = {"Plugins/SIBLING-PROVENANCE.json"}
        for n in names:
            if n in docs or n in licenses or n in provenance or n in exe:
                continue
            if not any(n == "Plugins/" + p + ".vst3" or n.startswith("Plugins/" + p + ".vst3/") for p in PLUGINS):
                raise ValueError("unexpected package member: " + n)
        for n in sorted(docs | licenses | provenance):
            if n not in names:
                raise ValueError("missing " + n)
        pinned = json.loads(z.read("Plugins/SIBLING-PROVENANCE.json"))
        if pinned.get("schema") != 1 or [p.get("name") for p in pinned.get("plugins", [])] != list(PLUGINS[1:]) or any(not re.fullmatch(r"[0-9a-f]{64}", p.get("sha256", "")) for p in pinned["plugins"]):
            raise ValueError("invalid sibling provenance")
        if ("SC220 commit: " + commit) not in z.read("BUILD-INFO.txt").decode("utf-8-sig").splitlines():
            raise ValueError("build provenance mismatch")
        if z.testzip() is not None:
            raise ValueError("ZIP CRC error")
        members = [{"path": n, "bytes": z.getinfo(n).file_size,
                    "sha256": hashlib.sha256(z.read(n)).hexdigest()} for n in sorted(names)]
    return {"schema": 1, "commit": commit, "zip": path.name,
            "bytes": path.stat().st_size, "sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
            "members": members, "hardware_qualified": False}

if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("zip", type=Path)
    p.add_argument("--commit", required=True)
    p.add_argument("--receipt", required=True, type=Path)
    args = p.parse_args()
    result = verify(args.zip, args.commit)
    args.receipt.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print("PASS: ZIP integrity and immutable source receipt:", result["sha256"])
