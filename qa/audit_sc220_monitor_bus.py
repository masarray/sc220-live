"""Audit the final generated native monitor path, not a historical generator."""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
def source(path):
    return (ROOT / path).read_text(encoding="utf-8")

# Script-mode CMake validates the production source after *all* overlays.
with tempfile.TemporaryDirectory(prefix="sc220-monitor-audit-") as directory:
    subprocess.run(["cmake", "-P", str(ROOT / "qa/verify_effective_cmake_pipeline.cmake")],
                   cwd=directory, check=True)
    generated = Path(directory) / "sc220-generated-qa"
    engines = list(generated.glob("*AudioEngine*.cpp"))
    if len(engines) != 1:
        raise AssertionError("expected exactly one generated engine")
    engine = engines[0].read_text(encoding="utf-8")

monitor = source("live/MonitorOutputClient.cpp")
push = monitor.split("void MonitorOutputClient::push (", 1)[1].split(
    "MonitorOutputClient::Status MonitorOutputClient::getStatus()", 1)[0]
assert "enqueueFromAudioThread" in push and "AcquireSRWLock" not in push
assert "EndpointInterlock::Role::aux" in monitor
assert "EndpointInterlock::Role::capture" in source("live/PcAudioLoopbackCapture.cpp")
assert engine.count("musicBlock.applyGainRamp") == 1
assert "musicCueBuffer" not in engine + source("live/LiveAudioEngine.h")
assert "musicCueBlock" not in engine
assert engine.count("monitorOutput.push (musicBlock, numSamples)") == 1
assert engine.count("monitorOutput.push (voiceBlock, numSamples)") == 1
assert engine.index("musicBlock.applyGainRamp") < engine.index("monitorOutput.push (musicBlock, numSamples)")
print("PASS: effective shared post-duck Music Cue, independent protected Program and worker-only endpoint routing")
