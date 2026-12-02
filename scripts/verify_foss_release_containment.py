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

assert (root / "LICENSE").read_bytes() == (root / "LICENSES/AGPL-3.0-only.txt").read_bytes()
assert "Recording Tech" in (root / "COPYRIGHT.md").read_text(encoding="utf-8")
assert "external_compatibility:" in ci
for label in ("Verify official ArSonKuPik VST3 SHA-256 and stage app",
              "Verify official ArSonVerb VST3 and bundle FX2",
              "Retrieve SHA256-pinned ArSonEQ and ArSonComp from sibling releases",
              "Verify final preview package and immutable receipt", "Upload qualification receipt only"):
    assert "      - name: " + label + "\n        if: github.event_name == 'workflow_dispatch' && inputs.external_compatibility" in ci
assert "SC220VstHostFixture COMMAND SC220BundledVstSmoke --fixture-only" in (root / "CMakeLists.txt").read_text(encoding="utf-8")
print("PASS: scoped AGPL license, opt-in external binary compatibility and fixture-only CTest contract")

assert "2026-12-02" in (root / "COPYRIGHT.md").read_text(encoding="utf-8")
assert "python qa/audit_sc220_public_tree.py --history" in ci
assert ci.index("Verify host-only engineering ZIP and receipt") < ci.index("Archive exact corresponding source") < ci.index("Inject offline GUI capture") < ci.index("Validate six native full-window captures") < ci.index("Upload qualified FOSS host candidate and corresponding source")
assert "if: success() && (github.event_name != 'workflow_dispatch' || !inputs.external_compatibility)" in ci
print("PASS: owner-authorized host candidate source archive and post-GUI artifact gate")
