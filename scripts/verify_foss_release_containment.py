#!/usr/bin/env python3
"""Check retired entrypoints fail closed before their legacy implementation."""
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[1]
scripts = root / "scripts"
guard = "& (Join-Path $PSScriptRoot 'check-sc220-release-contract.ps1')"
names = (
    "release-sc220-windows.ps1", "approve-sc220-public-release.ps1",
    "start-sc220-local-release.ps1", "publish-sc220-download.ps1",
    "package-sc220-installer.ps1", "package-sc220-windows.ps1",
    "package-live-windows.ps1", "build-asio-vst3-hardware-preview.ps1",
    "build-live-windows.ps1",
)
for name in names:
    data = (scripts / name).read_text(encoding="utf-8")
    anchor = "$ErrorActionPreference = 'Stop'"
    suffix = data.split(anchor, 1)[1].splitlines()
    executable = next(line.strip() for line in suffix if line.strip() and not line.lstrip().startswith("#"))
    assert executable == guard, name
contract = (scripts / "check-sc220-release-contract.ps1").read_text(encoding="utf-8").strip()
assert contract.startswith("throw "), "Legacy guard must unconditionally throw"
shell = scripts / "package-portable.sh"
data = shell.read_text(encoding="utf-8")
assert data.split("set -euo pipefail", 1)[1].strip().splitlines()[1] == "exit 1"
result = subprocess.run(["bash", str(shell)], capture_output=True, text=True)
assert result.returncode == 1 and "retired" in result.stderr
local = (scripts / "run-sc220-local-qa.ps1").read_text(encoding="utf-8")
ci = (root / ".github/workflows/sc220-public-windows-ci.yml").read_text(encoding="utf-8")
for target in ("SC220Live", "SC220LoudnessAudit", "SC220ProgrammeAnalyzerAudit",
               "SC220PleasantPresenceAudit", "SC220BundledVstSmoke",
               "SC220BroadcastIsolationAudit", "SC220RealtimeTelemetryAudit",
               "SC220HardwareTraceAudit"):
    assert target in local and target in ci, target
assert "sync-askp" not in local and "audit_sc220_public_tree.py" in local
print("PASS: legacy release containment and public local QA source contract")
