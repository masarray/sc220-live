# P25 local field handoff (not a release)
Production commit: 4b1466dd967e8c4d00ab839286a11aa473377640
Verified reference: https://github.com/masarray/sc220-live/actions/runs/46745872154

The previous CI job qualified the package but retained only its receipt. The old hardware preview script is branch-specific and does not target this candidate. This branch supplies a local-only launcher using the nine PowerShell run blocks from the successful receipt-only workflow, with an immutable detached worktree, fail-closed prerequisites and no upload/publish steps.

## Run on the authorized Windows x64 development workstation
Requirements: Git, Python, CMake/CTest, Visual Studio 2022 Desktop C++ workload/Windows SDK, network access to pinned dependencies. Use a short unused worktree path. PowerShell:
```powershell
# Save Start-SC220-P25-Field.ps1 from this QA branch, review it, then run:
& .\Start-SC220-P25-Field.ps1 -Repository C:\path\to\sc220-live -Worktree C:\sc220-p25-field
```
The launcher is not part of the frozen production commit. It builds that exact source in a new detached worktree, runs source audits, CTest, four pinned VST3 host checks and ZIP verification. It leaves the archive, matching receipt and build tree on the workstation. Existing checkout and branches are unchanged. If a step fails, stop and retain logs; do not substitute an older archive or claim PASS.

## Field acceptance
Extract the entire verified ZIP into a new directory. Retain its SHA256 receipt. Record hardware, driver, Windows, buffer, sample rate, OBS and timestamp. Follow HARDWARE-TEST.md (H01–H10 and P25 extensions); record PASS/FAIL/NOT RUN with evidence. Do not run unsupported buffers. Export diagnostic CSV and use analyze_sc220_trace.py. Software CI is not physical acceptance.

## Publication boundary
Local development use only by authorized personnel; no GitHub release, artifact upload, driver installation or source visibility change. The historical CI ZIP hash is not the hash of a new local package. Direct renderer and plugin distribution rights, source visibility policy, main integration and public release approval remain external gates. Stable installer qualification is separate. The launcher is source-equivalent to successful CI steps; it has not been executed on this workstation by the assistant.

The entrypoint pins both the qualified production source and original reviewed launcher, checks the repository origin, rejects an existing destination, and verifies that ZIP and receipt exist. It does not change the current checkout or publish anything. Windows execution remains NOT RUN.

## Prevent launching the old GUI
SC220 Live is single-instance; the window X hides it to the tray. Stop any live session and select **Exit SC220 Live** from the tray before starting the new candidate. Public releases and shortcuts still target older versions. After a successful local build, use the verified launcher from this QA branch:

```powershell
& .\Start-SC220-P25-Verified.ps1 -Worktree C:\sc220-p25-field -Destination C:\sc220-p25-4b1466d-run
```

It checks the local package receipt, revalidates the archive, compares every extracted member hash, rejects running SC220 instances, and starts the exact extracted executable by absolute path. It does not kill processes, install software, change shortcuts or publish a release. A live process check is not visual/audio acceptance. Execution on Windows remains NOT RUN.
