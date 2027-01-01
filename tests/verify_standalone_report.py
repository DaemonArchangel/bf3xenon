"""Strict host decoder for a single complete original BXH1/BXH2/BXH3/BXH4 probe capture.

A passing decode establishes report consistency, not origin or execution.
No game logs or arbitrary console memory are accepted.
"""
import argparse
import json
import pathlib
import re
import struct

MAX_BYTES = 576
ARCH_GOLDEN = bytes.fromhex(
    "12345678b791f3dd8acf13579bde024629068d112d5cd4d31234567800000001")
WORK_GOLDEN = bytes.fromhex(
    "0000010000000700000000d0000001d0cb5dc91ef6d21bfcccaf2c08936e3a18d1cc8d49015d008a")
NAV_GOLDEN = bytes.fromhex("42584e31010403030401000000000000")
MOTION_FIELDS = ("motion_sessions", "motion_ticks", "motion_commands", "motion_claims",
                 "motion_sparse_claims", "motion_duplicate_rejections", "motion_arrivals",
                 "motion_unavailable", "motion_stalls")
MOTION_GOLDEN = (15, 3840, 74403, 5450, 698, 5450, 73324, 3822, 0)
MOTION_DIGEST = 0x36e2a94ef6a407e2
CONTROL_FIELDS = ("neutral_controls", "aim_controls", "action_controls",
                  "engagement_holds", "engagement_ticks")
CONTROL_GOLDEN = (160690, 6031, 2951, 17329, 26311)
ENGAGEMENT_DIGEST = 0xded951903295beed
SELECTION_DIGEST = 0x3b7a26495476eafc


def require(condition, message):
    if not condition:
        raise ValueError(message)


def decode(raw, expected_endian=None, expected_pointer=None, expected_version=None):
    require(len(raw) <= MAX_BYTES, "capture exceeds bound")
    # Accept CRLF from the screen sink or LF from a host transcript.
    require(b"\r" not in raw.replace(b"\r\n", b"\n"), "bare carriage return")
    raw = raw.replace(b"\r\n", b"\n")
    require(raw.endswith(b"\n"), "missing final newline")
    lines = raw[:-1].split(b"\n")
    prefix = lines[0][:4]
    require(prefix in (b"BXH1", b"BXH2", b"BXH3", b"BXH4") and lines[0] == prefix+b" BEGIN",
            "missing/incomplete frame")
    version = int(prefix[-1:])
    if expected_version is not None:
        require(version == expected_version, "wrong report version")
    tags = (b"A0", b"A1", b"A2", b"W0", b"W1", b"W2", b"W3", b"N0")
    if version >= 2:
        tags += (b"M0", b"M1", b"M2")
    if version >= 3:
        tags += (b"C0", b"C1")
    require(len(lines) == len(tags)+2, "missing/incomplete frame")
    require(lines[-1] == prefix+b" END 00", "non-success terminal status")
    chunks = {}
    for index, tag in enumerate(tags, 1):
        m = re.fullmatch(prefix + rb" " + tag + rb" ([0-9a-f]{32})", lines[index])
        require(m is not None, "invalid chunk, order, length or hex")
        chunks[tag] = bytes.fromhex(m.group(1).decode("ascii"))
    a = b"".join(chunks[t] for t in (b"A0", b"A1", b"A2"))
    w = b"".join(chunks[t] for t in (b"W0", b"W1", b"W2", b"W3"))
    n = chunks[b"N0"]
    require(a[:5] == b"BXA1\x01" and a[16:] == ARCH_GOLDEN, "architecture golden mismatch")
    require(a[5] in (1, 2) and a[6] in (4, 8) and a[7] in (4, 8), "unknown architecture")
    endian = "big" if a[5] == 1 else "little"
    if expected_endian:
        require(endian == expected_endian, "wrong endian")
    if expected_pointer:
        require(a[6] == expected_pointer, "wrong pointer width")
    # The compiler layout is reported, not assumed to be a specific ABI.
    align32, align64, alignptr, alignstruct, total, off32, off64, offptr = a[8:16]
    require(all(v in (1, 2, 4, 8, 16) for v in (align32, align64, alignptr, alignstruct)),
            "invalid alignment")
    require(alignstruct >= max(align32, align64, alignptr) and total > 0 and
            total % alignstruct == 0 and 0 < off32 <= off64 - 4 and
            off64 <= offptr - 8 and offptr + a[6] <= total and
            off32 % align32 == 0 and off64 % align64 == 0 and offptr % alignptr == 0,
            "incoherent layout")
    require(w[:8] == b"BXP1\x01\0\0\0" and w[24:] == WORK_GOLDEN, "workload golden mismatch")
    pipeline, scheduler, workspace, frame = struct.unpack(">4I", w[8:24])
    require(0 < scheduler <= pipeline <= workspace <= 1024 * 1024 and 0 < frame <= pipeline,
            "incoherent workload sizes")
    require(n == NAV_GOLDEN, "navigation golden mismatch")
    result = {"result": "report_consistent", "version": version, "endian": endian, "pointer_bytes": a[6],
            "long_bytes": a[7], "layout_bytes": total,
            "pipeline_bytes": pipeline, "scheduler_bytes": scheduler,
            "workspace_bytes": workspace, "frame_bytes": frame,
            "applied_ticks_per_replay": 256, "decisions_per_replay": 1792,
            "injected_faults": 208, "fault_trace_records": 464,
            "clean_trace": w[40:48].hex(), "fault_trace": w[48:56].hex(),
            "final_state": w[56:64].hex(),
            "navigation_settled": n[5], "navigation_moves": n[6],
            "navigation_holds": n[7], "navigation_stops": n[8],
            "navigation_unreachable": n[9],
            "scope": "consistent original report only; execution provenance unverified"}
    if version >= 2:
        motion = b"".join(chunks[t] for t in (b"M0", b"M1", b"M2"))
        require(motion[:4] == b"BXM1", "motion magic mismatch")
        *counts, digest = struct.unpack(">9IQ", motion[4:])
        require(tuple(counts) == MOTION_GOLDEN and digest == MOTION_DIGEST,
                "motion golden mismatch")
        result.update(zip(MOTION_FIELDS, counts))
        result["motion_digest"] = f"{digest:016x}"
    if version >= 3:
        control = chunks[b"C0"] + chunks[b"C1"]
        magic, golden = (b"BXC1", ENGAGEMENT_DIGEST) if version == 3 else (b"BXC2", SELECTION_DIGEST)
        require(control[:4] == magic, "control magic mismatch")
        *counts, digest = struct.unpack(">5IQ", control[4:])
        require(tuple(counts) == CONTROL_GOLDEN and digest == golden,
                "engagement golden mismatch")
        result.update(zip(CONTROL_FIELDS, counts))
        field = "engagement_digest" if version == 3 else "selection_digest"
        result[field] = f"{digest:016x}"
    return result


def main():
    p = argparse.ArgumentParser()
    p.add_argument("report", type=pathlib.Path)
    p.add_argument("--expect-endian", choices=("big", "little"))
    p.add_argument("--expect-pointer", type=int, choices=(4, 8))
    p.add_argument("--expect-version", type=int, choices=(1, 2, 3, 4))
    args = p.parse_args()
    try:
        with args.report.open("rb") as f:
            report = decode(f.read(MAX_BYTES + 1), args.expect_endian, args.expect_pointer, args.expect_version)
        print(json.dumps(report, indent=2, sort_keys=True))
    except (OSError, ValueError) as e:
        p.exit(1, f"FAIL: {e}\n")


if __name__ == "__main__":
    main()
