"""Check the host-only CSV report contract; no clock or throughput thresholds."""
import csv
import sys

CASES = {
    (0, 0): "b738e9451172d093",
    (1, 1): "29178d3334ca3930",
    (32, 7): "a4421f97d59de432",
    (64, 8): "c5a19f2fa8e72c5b",
    (64, 64): "47e68562509b4f91",
    (128, 16): "75ab2e4704886ef9",
    (128, 128): "b8d03ad691d28a93",
}
MODES = ("serial", "burst", "threaded")
QUANTILES = ("p50", "p95", "p99", "max")
STAGES = ("encode", "publish", "apply")
NUMBERS = ["agents", "budget", "frames", "decisions", "wire_bytes",
           "full_events", "empty_polls", "elapsed_ns"] + [
               f"{stage}_{q}_ns" for stage in STAGES for q in QUANTILES
           ]

def verify(path):
    with open(path, newline="", encoding="utf-8") as stream:
        reader = csv.DictReader(stream)
        assert reader.fieldnames == ["mode", *NUMBERS, "final_fingerprint"]
        seen = set()
        for row in reader:
            assert None not in row and all(v is not None for v in row.values())
            n = {name: int(row[name]) for name in NUMBERS}
            assert all(value >= 0 for value in n.values())
            pair = n["agents"], n["budget"]
            key = row["mode"], *pair
            assert pair in CASES and row["mode"] in MODES and key not in seen
            seen.add(key)
            assert row["final_fingerprint"] == CASES[pair]
            assert n["frames"] == 2048
            assert n["decisions"] == 2048 * min(pair)
            assert n["wire_bytes"] == 2048 * (16 + 4 * pair[0])
            if row["mode"] != "threaded":
                assert n["empty_polls"] == 0
                assert n["full_events"] == (256 if row["mode"] == "burst" else 0)
            for stage in STAGES:
                times = [n[f"{stage}_{q}_ns"] for q in QUANTILES]
                assert sorted(times) == times
        assert seen == {(mode, *pair) for mode in MODES for pair in CASES}
    print("PASS: 21 CSV profiles, exact counts and golden fingerprints, ordered quantiles")

if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("Usage: test_pipeline_profile.py FILE.csv")
    verify(sys.argv[1])
