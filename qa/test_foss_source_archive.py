"""Regression: source ZIP preserves canonical blobs, excludes untracked data."""
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
from package_sc220_corresponding_source import archive

def git(where, *args):
    return subprocess.check_output(["git", "-C", str(where), *args])

with tempfile.TemporaryDirectory() as temp:
    root = Path(temp)
    repo = root / "repo"
    repo.mkdir()
    git(repo, "init", "-q")
    git(repo, "config", "user.name", "SC220 QA")
    git(repo, "config", "user.email", "qa@example.invalid")
    (repo / ".gitattributes").write_bytes(b"*.bat text eol=crlf\n")
    (repo / "build.bat").write_bytes(b"echo QA\n")
    (repo / "LICENSE").write_bytes(b"QA fixture\n")
    git(repo, "add", ".")
    git(repo, "commit", "-qm", "source fixture")
    commit = git(repo, "rev-parse", "HEAD").decode().strip()
    (repo / "local-only.txt").write_bytes(b"not tracked\n")
    result = archive(repo, commit, root / "source.zip")
    assert result["files"] == 3
    with zipfile.ZipFile(root / "source.zip") as z:
        assert z.read("build.bat") == git(repo, "show", "HEAD:build.bat") == b"echo QA\n"
        assert "local-only.txt" not in z.namelist()
    (repo / "LICENSE").write_bytes(b"modified\n")
    try:
        archive(repo, commit, root / "dirty.zip")
    except ValueError as exc:
        assert "dirty" in str(exc)
    else:
        raise AssertionError("Dirty source accepted")
print("PASS: exact source ZIP preserves raw Git blobs and excludes untracked data")
