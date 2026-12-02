"""Archive exact checked-out Git trees, without history or untracked data."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import zipfile

ROOT = Path(__file__).resolve().parents[1]
JUCE = "2cdfca8feb300fb424002ba2c2751569e5bacb64"
def git(where, *args):
    return subprocess.check_output(["git", "-C", str(where), *args])
def digest(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()
def archive(where, revision, dest):
    if git(where, "rev-parse", "HEAD").decode().strip() != revision:
        raise ValueError("Wrong source revision: " + str(where))
    if git(where, "status", "--porcelain", "--untracked-files=no").strip():
        raise ValueError("Tracked checkout is dirty: " + str(where))
    expected = {}
    modes = {}
    for row in git(where, "ls-tree", "-r", "-z", revision).split(b"\0"):
        if not row:
            continue
        meta, name = row.split(b"\t", 1)
        mode, kind, oid = meta.split()
        if kind != b"blob" or mode not in (b"100644", b"100755"):
            raise ValueError("Unsupported gitlink/symlink in source tree")
        name = name.decode("utf-8")
        expected[name] = oid.decode()
        modes[name] = int(mode, 8)
    # git archive can apply EOL/export attributes. Read exact raw Git blobs
    # instead, preserve executable modes, and verify every archived byte.
    with zipfile.ZipFile(dest, "x", compression=zipfile.ZIP_DEFLATED) as z:
        with subprocess.Popen(["git", "-C", str(where), "cat-file", "--batch"],
                              stdin=subprocess.PIPE, stdout=subprocess.PIPE) as proc:
            for name, oid in sorted(expected.items()):
                proc.stdin.write(oid.encode() + b"\n")
                proc.stdin.flush()
                header = proc.stdout.readline().split()
                if len(header) != 3 or header[0] != oid.encode() or header[1] != b"blob":
                    raise ValueError("Unexpected Git object header")
                size = int(header[2])
                data = proc.stdout.read(size)
                if len(data) != size or proc.stdout.read(1) != b"\n":
                    raise ValueError("Truncated Git object")
                info = zipfile.ZipInfo(name)
                info.create_system = 3
                info.external_attr = modes[name] << 16
                z.writestr(info, data, compress_type=zipfile.ZIP_DEFLATED)
            proc.stdin.close()
            if proc.wait() != 0:
                raise ValueError("Git object reader failed")
    with zipfile.ZipFile(dest) as z:
        names = [n for n in z.namelist() if not n.endswith("/")]
        if len(names) != len(expected) or set(names) != set(expected) or z.testzip() is not None:
            raise ValueError("Source archive membership/CRC mismatch")
        for name, oid in expected.items():
            data = z.read(name)
            if data.startswith(b"version https://git-lfs.github.com/spec/v1\n"):
                raise ValueError("Source archive contains unresolved LFS pointer")
            actual = hashlib.sha1(b"blob " + str(len(data)).encode() + b"\0" + data).hexdigest()
            if actual != oid:
                raise ValueError("Source blob mismatch: " + name)
    return {"commit": revision, "files": len(expected), "sha256": digest(dest)}

def main():
    p = argparse.ArgumentParser()
    p.add_argument("--commit", required=True)
    p.add_argument("--juce", required=True, type=Path)
    p.add_argument("--output", required=True, type=Path)
    a = p.parse_args()
    out = a.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    for name in ("SC220-source.zip", "JUCE-source.zip", "SOURCE-INFO.json", "SHA256SUMS.txt"):
        if (out / name).exists():
            raise ValueError("Refuse to overwrite " + name)
    host = out / "SC220-Live-host-QA.zip"
    receipt = out / "SC220-host-receipt.json"
    info = json.loads(receipt.read_text(encoding="utf-8"))
    if info["commit"] != a.commit or info["juce_commit"] != JUCE or info["sha256"] != digest(host):
        raise ValueError("Host package source mismatch")
    sc = archive(ROOT, a.commit, out / "SC220-source.zip")
    ju = archive(a.juce.resolve(), JUCE, out / "JUCE-source.zip")
    (out / "SOURCE-INFO.json").write_text(json.dumps({"schema": 1, "SC220": sc, "JUCE": ju,
        "hardware_qualified": False}, indent=2) + "\n", encoding="utf-8")
    names = ("SC220-Live-host-QA.zip", "SC220-host-receipt.json", "SC220-source.zip",
             "JUCE-source.zip", "SOURCE-INFO.json")
    (out / "SHA256SUMS.txt").write_text("".join(digest(out / n) + "  " + n + "\n" for n in names), encoding="utf-8")
    print("PASS: exact corresponding source:", sc["files"], "SC220 blobs,", ju["files"], "JUCE blobs")

if __name__ == "__main__":
    main()
