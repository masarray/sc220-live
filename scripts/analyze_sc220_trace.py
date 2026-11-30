"""Offline review of SC220 P24 CSV evidence; never awards physical PASS."""
import argparse
import csv
import itertools
import json
import math
import re
from pathlib import Path

HEADER = (
    "elapsed_ms,device_epoch,heartbeat,profile_count,rate_hz,block_frames,running,asio,engine_enabled,go_live,"
    "recovery_pending,callback_busy,retries,deadline_misses,dropouts,cpu_pct,p95_pct,p99_pct,max_pct,"
    "telemetry_valid,telemetry_drops,pc_enabled,pc_running,pc_primed,pc_loop_blocked,pc_buffer_frames,pc_underflows,pc_overflows,pc_ppm,"
    "bc_running,bc_primed,bc_rate_hz,bc_buffer_frames,bc_padding_frames,bc_underflows,bc_overflows,bc_reconnects,bc_ppm,bc_gain_db,"
    "aux_running,aux_primed,aux_underflows,aux_overflows,aux_ppm,fx_loaded_mask,fx_enabled_mask"
).split(",")
FLOATS = {"elapsed_ms", "rate_hz", "cpu_pct", "p95_pct", "p99_pct", "max_pct", "pc_ppm", "bc_ppm", "bc_gain_db", "bc_rate_hz", "aux_ppm"}
FLAGS = {"running", "asio", "engine_enabled", "go_live", "recovery_pending", "callback_busy", "telemetry_valid",
         "pc_enabled", "pc_running", "pc_primed", "pc_loop_blocked", "bc_running", "bc_primed", "aux_running", "aux_primed"}
PHASE = ("device_epoch", "rate_hz", "block_frames", "running", "asio", "engine_enabled", "go_live",
         "pc_enabled", "fx_loaded_mask", "fx_enabled_mask")
COUNTERS = ("profile_count", "deadline_misses", "dropouts", "telemetry_drops",
            "pc_underflows", "pc_overflows", "bc_underflows", "bc_overflows", "bc_reconnects", "aux_underflows", "aux_overflows")

def review(path):
    with Path(path).open(encoding="utf-8-sig", newline="") as f:
        metadata = f.readline().strip()
        m = re.fullmatch(r"# sc220_hardware_trace_v1,commit=([0-9a-f]{40}|unknown-local-build),capacity_reached=([01])", metadata)
        if not m:
            raise ValueError("unknown trace schema or commit")
        reader = csv.DictReader(f)
        if reader.fieldnames != HEADER:
            raise ValueError("unexpected trace columns")
        rows = []
        for raw in reader:
            if len(rows) >= 14401 or None in raw or any(v is None for v in raw.values()):
                raise ValueError("invalid trace row count or width")
            row = {k: float(v) if k in FLOATS else int(v) for k, v in raw.items()}
            if not all(math.isfinite(v) for v in row.values()):
                raise ValueError("nonfinite trace value")
            if any(row[k] not in (0, 1) for k in FLAGS):
                raise ValueError("invalid trace flag")
            if any(row[k] < 0 for k in COUNTERS):
                raise ValueError("negative counter")
            if row["elapsed_ms"] < 0 or (rows and row["elapsed_ms"] < rows[-1]["elapsed_ms"]):
                raise ValueError("nonmonotonic timestamps")
            rows.append(row)
    if not rows:
        raise ValueError("empty trace")
    result = {"commit": m[1], "capacity_reached": m[2] == "1", "rows": len(rows),
              "duration_s": (rows[-1]["elapsed_ms"] - rows[0]["elapsed_ms"]) / 1000,
              "sample_gaps_over_1500ms": sum(b["elapsed_ms"]-a["elapsed_ms"] > 1500 for a,b in zip(rows, rows[1:])),
              "phases": [], "physical_qualified": False}
    def phase(row):
        return tuple(row[k] for k in PHASE)

    # Count observable increments only within a common device epoch.
    # A reset or epoch boundary leaves an unknown interval, never a clean PASS.
    def evidence(pairs, key):
        increments = 0
        unknown = 0
        for a, b in pairs:
            if a["device_epoch"] != b["device_epoch"] or b[key] < a[key]:
                unknown += 1
            else:
                increments += b[key] - a[key]
        return {"observed_increment": increments, "unknown_intervals": unknown}

    pairs = list(zip(rows, rows[1:]))
    transitions = [(a, b) for a, b in pairs if phase(a) != phase(b)]
    result["deadline_miss_evidence"] = evidence(pairs, "deadline_misses")
    result["transition_deadline_miss_evidence"] = evidence(transitions, "deadline_misses")
    for key, group in itertools.groupby(rows, key=phase):
        g = list(group)
        first, last = g[0], g[-1]
        # Refuse a net delta if any counter reset within a phase; a reset
        # must not disguise missed deadlines or secondary FIFO failures.
        deltas = {k: last[k]-first[k] if all(b[k]>=a[k] for a,b in zip(g,g[1:])) else None for k in COUNTERS}
        phase_pairs = list(zip(g, g[1:]))
        misses = evidence(phase_pairs, "deadline_misses")
        measured = bool(key[3] and key[4] and key[5] and deltas["profile_count"] is not None and deltas["profile_count"] > 0)
        result["phases"].append({
            **dict(zip(PHASE, key)), "rows": len(g),
            "start_s": first["elapsed_ms"]/1000, "end_s": last["elapsed_ms"]/1000,
            "deltas": deltas, "measured_active_asio": measured,
            "session_p99_at_end_pct": last["p99_pct"] if measured else None,
            "session_max_at_end_pct": last["max_pct"] if measured else None,
            "observed_p99_over_70": bool(measured and last["p99_pct"] > 70),
            "observed_new_deadline_misses": True if misses["observed_increment"] > 0
                else None if misses["unknown_intervals"] or not measured else False,
            "deadline_miss_evidence": misses,
            "counter_reset": [k for k,v in deltas.items() if v is None],
            "recovery_pending_rows": sum(r["recovery_pending"] for r in g),
            "callback_busy_rows": sum(r["callback_busy"] for r in g),
            "pc_ppm_minmax": [min(r["pc_ppm"] for r in g), max(r["pc_ppm"] for r in g)],
            "broadcast_ppm_minmax": [min(r["bc_ppm"] for r in g), max(r["bc_ppm"] for r in g)],
        })
    result["limitations"] = ["Cumulative session percentiles are not interval quantiles.",
        "Phase deltas exclude transitions; transition and whole-trace observed increments are reported separately. Unknown intervals and initial counter values preclude proof of zero misses.",
        "No driver XRUN, electrical latency, listening, OBS or GUI proof."]
    return result

if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("trace", type=Path)
    p.add_argument("--output", type=Path)
    args = p.parse_args()
    report = json.dumps(review(args.trace), indent=2) + "\n"
    if args.output:
        args.output.write_text(report, encoding="utf-8")
    else:
        print(report, end="")
