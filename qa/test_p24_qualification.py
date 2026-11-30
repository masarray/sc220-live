"""Deterministic synthetic regression of P24 package/trace gates."""
import csv
import json
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
from verify_sc220_preview import verify, PLUGINS
from analyze_sc220_trace import review, HEADER

COMMIT = "a" * 40
class QualificationTests(unittest.TestCase):
    def test_package(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "preview.zip"
            files = {"SC220 Live.exe": b"MZfixture", "BUILD-INFO.txt": ("SC220 commit: "+COMMIT).encode(),
                     "THIRD_PARTY_NOTICES.md": b"notice", "HARDWARE-TEST.md": b"test",
                     "analyze_sc220_trace.py": b"# fixture"}
            files.update({"Plugins/"+p+".vst3/Contents/x86_64-win/"+p+".vst3": b"MZfixture" for p in PLUGINS})
            files.update({"Plugins/"+p+"-AGPL-3.0.txt": b"fixture" for p in PLUGINS[1:]})
            files["Plugins/SIBLING-PROVENANCE.json"] = json.dumps({"schema": 1, "plugins": [{"name": p, "sha256": "a"*64} for p in PLUGINS[1:]]}).encode()
            def write(members):
                with zipfile.ZipFile(path, "w") as z:
                    for n, data in members.items():
                        z.writestr(n, data)
            write(files)
            receipt = verify(path, COMMIT)
            self.assertFalse(receipt["hardware_qualified"])
            self.assertEqual(len(receipt["members"]), len(files))
            with self.assertRaises(ValueError):
                verify(path, "b"*40)
            for name in ("../escape", "PRIVATE.txt", "debug.pdb", "sc220 live.EXE"):
                write({**files, name: b"bad"})
                with self.assertRaises(ValueError):
                    verify(path, COMMIT)
            write({k:v for k,v in files.items() if "ArSonEQ.vst3" not in k})
            with self.assertRaises(ValueError):
                verify(path, COMMIT)
            write({**files, "Plugins/SIBLING-PROVENANCE.json": b"{}"})
            with self.assertRaises(ValueError):
                verify(path, COMMIT)
            write({k:v for k,v in files.items() if k != "Plugins/ArSonComp-AGPL-3.0.txt"})
            with self.assertRaises(ValueError):
                verify(path, COMMIT)

    def test_trace(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "trace.csv"
            initial = dict.fromkeys(HEADER, 0)
            initial.update(device_epoch=1, rate_hz=48000, block_frames=128, running=1, asio=1,
                           engine_enabled=1, profile_count=1, p99_pct=50, fx_loaded_mask=7)
            rows = [initial, {**initial,"elapsed_ms":500,"profile_count":100,"deadline_misses":1,"p99_pct":80},
                    {**initial,"elapsed_ms":2500,"profile_count":200,"deadline_misses":0,"p99_pct":81},
                    {**initial,"elapsed_ms":3000,"device_epoch":2,"profile_count":3}]
            def write():
                with path.open("w", newline="", encoding="utf-8") as f:
                    f.write("# sc220_hardware_trace_v1,commit="+COMMIT+",capacity_reached=0\n")
                    writer = csv.DictWriter(f, fieldnames=HEADER)
                    writer.writeheader()
                    writer.writerows(rows)
            write()
            report = review(path)
            self.assertFalse(report["physical_qualified"])
            self.assertEqual(report["sample_gaps_over_1500ms"], 1)
            self.assertEqual(len(report["phases"]), 2)
            self.assertIsNone(report["phases"][0]["deltas"]["deadline_misses"])
            self.assertTrue(report["phases"][0]["observed_new_deadline_misses"])
            self.assertEqual(report["deadline_miss_evidence"], {"observed_increment": 1, "unknown_intervals": 2})
            self.assertEqual(report["transition_deadline_miss_evidence"]["unknown_intervals"], 1)
            self.assertIsNone(report["phases"][1]["observed_new_deadline_misses"])
            self.assertTrue(report["phases"][0]["observed_p99_over_70"])
            self.assertFalse(report["phases"][1]["measured_active_asio"])
            rows.append({**rows[-1], "elapsed_ms": 3500, "go_live": 1, "deadline_misses": 2})
            write()
            self.assertEqual(review(path)["transition_deadline_miss_evidence"]["observed_increment"], 2)
            rows[-1]["deadline_misses"] = -1
            write()
            with self.assertRaises(ValueError):
                review(path)
            rows[-1]["deadline_misses"] = 2
            rows[-1]["elapsed_ms"] = 100
            write()
            with self.assertRaises(ValueError):
                review(path)

if __name__ == "__main__":
    unittest.main()
