"""Audit an original, combined relocatable workload and compiler stack reports."""
import argparse
import pathlib
import re

from audit_arch_object import MACHINES, readelf

# Ordinary C byte primitives and known compiler-generated arithmetic/register
# helpers can remain for a final platform link. They are not title imports.
MEMORY = {"memcpy", "memmove", "memset", "memcmp"}
COMPILER = re.compile(r"(?:__(?:u?div|u?mod|mul|ashl|ashr|lshr)di3|"
                      r"_(?:save|rest)(?:gpr|fpr|vr)_[0-9]+(?:_x)?)\Z")
SOURCES = ("bot_policy", "bot_scheduler", "synthetic_workload", "snapshot",
           "frame_pipeline", "diagnostic", "workload_probe")


def audit(path, machine, stack_dir, adapter=False):
    elfclass, endian, label = MACHINES[machine]
    header = readelf(path, "-h")
    fields = dict(line.strip().split(":", 1) for line in header.splitlines()
                  if ":" in line)
    assert fields["Class"].strip() == elfclass
    assert endian in fields["Data"]
    assert fields["Machine"].strip() == label
    assert fields["Type"].strip().startswith("REL ")
    symbols = readelf(path, "-Ws")
    unresolved = set()
    exports = set()
    for line in symbols.splitlines():
        if not re.match(r"\s*\d+:", line):
            continue
        parts = line.split(maxsplit=7)
        if len(parts) != 8:
            continue
        _, _, _, kind, binding, _, index, name = parts
        if index == "UND":
            unresolved.add(name)
        elif kind == "FUNC" and binding in ("GLOBAL", "WEAK"):
            exports.add(name)
    assert "bx_workload_probe" in exports
    for required in ("Scheduler4step", "Scheduler11fingerprint", "FramePipeline9try_apply",
                     "DiagnosticTrace6append", "encode_snapshot", "decode_snapshot",
                     "synthetic_observation"):
        assert any(required in name for name in exports), required
    if adapter:
        for required in ("MatchAdapter5start", "MatchAdapter7advance", "MatchAdapter4stop",
                         "ProviderConformance3run", "ProviderConformance13retry_cleanup",
                         "RouteField9configure", "RouteField5begin",
                         "RouteField4step", "RouteField5query",
                         "WaypointPlan9configure", "WaypointPlan5begin",
                         "WaypointPlan4step", "WaypointPlan5query",
                         "RouteFollower5start", "RouteFollower7advance",
                         "GoalPool9configure", "GoalPool7request",
                         "GoalPool7release", "GoalPool4step", "GoalPool10ready_plan",
                         "MotionBridge5start", "MotionBridge7advance",
                         "MotionBridge4stop", "MotionBridge5claim",
                         "MotionBridge15project_control", "MotionBridge13claim_control", "MotionBridge13select_target", "MotionBridge18project_perception", "MotionBridge16claim_perception"):
            assert any(required in name for name in exports), required
    unknown = sorted(name for name in unresolved
                     if name not in MEMORY and not COMPILER.fullmatch(name))
    sections = readelf(path, "-SW")
    totals = {"exec": 0, "readonly": 0, "writable": 0}
    for line in sections.splitlines():
        m = re.match(r"\s*\[\s*\d+\]\s+(\S+)\s+\S+\s+[0-9a-f]+\s+[0-9a-f]+\s+([0-9a-f]+)\s+[0-9a-f]+\s+([A-Za-z]+)\s", line)
        if not m:
            continue
        name, size, flags = m.groups()
        if "A" not in flags:
            continue
        assert not ("W" in flags and "X" in flags), name
        assert "T" not in flags, f"Unexpected TLS section {name}"
        assert not name.startswith((".init_array", ".fini_array", ".ctors", ".dtors")), name
        totals["exec" if "X" in flags else "writable" if "W" in flags else "readonly"] += int(size, 16)
    assert totals["exec"] > 0
    assert totals["writable"] == 0, "Unexpected writable static state"
    print(header, sections, symbols, sep="\n")
    print("Remaining named external symbols:", ", ".join(sorted(unresolved)) or "none")
    print("Allocated section bytes (without link padding):", totals)
    max_frame = (0, "")
    entries = 0
    for source in SOURCES + (("match_adapter", "provider_conformance", "route_field", "route_follow", "goal_pool", "motion_bridge") if adapter else ()):
        path = pathlib.Path(stack_dir) / (source + ".su")
        assert path.is_file(), f"Missing stack report: {path}"
        for line in path.read_text().splitlines():
            name, size, kind = line.rsplit("\t", 2)
            assert kind in ("static", "dynamic,bounded", "dynamic, bounded"), line
            assert size.isdigit(), line
            max_frame = max(max_frame, (int(size), name))
            entries += 1
            print(line)
    assert entries > 0
    print(f"Stack usage: {entries} functions, largest reported frame={max_frame[0]} bytes ({max_frame[1]}); not a nested call-chain or interrupt bound")
    assert not unknown, f"Unexpected external dependencies: {unknown}"
    print(f"PASS: {machine} combined workload, all original interfaces defined, no writable static state; "
          f"{len(unresolved)} known runtime helpers remain")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("object")
    parser.add_argument("machine", choices=("x86_64", "ppc32"))
    parser.add_argument("stack_dir")
    parser.add_argument("--adapter", action="store_true")
    args = parser.parse_args()
    audit(args.object, args.machine, args.stack_dir, args.adapter)
