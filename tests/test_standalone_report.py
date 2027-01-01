"""Exercise the actual hosted report and adversarial capture mutations."""
import pathlib
import subprocess
import sys
from verify_standalone_report import decode

probe = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "build/test-standalone")
raw = subprocess.check_output([str(probe.resolve()), "--report"], timeout=30)
result = decode(raw)
assert result["result"] == "report_consistent" and result["version"] == 4
assert result["motion_ticks"] == 3840 and result["motion_digest"] == "36e2a94ef6a407e2"
assert decode(raw, expected_version=4) == result
assert decode(raw.replace(b"\n", b"\r\n")) == result
assert decode(raw, result["endian"], result["pointer_bytes"]) == result
rejects = 0


def reject(b, *args):
    global rejects
    try:
        decode(b, *args)
    except ValueError:
        rejects += 1
        return
    raise AssertionError(f"unexpected valid capture: {b!r}")


for cut in range(len(raw)):
    reject(raw[:cut])
lines = raw.splitlines(keepends=True)
for i in range(len(lines)):
    reject(b"".join(lines[:i] + lines[i+1:]))
    reject(b"".join(lines[:i] + [lines[i], lines[i]] + lines[i+1:]))
for i in range(len(lines)-1):
    wrong = lines[:]
    wrong[i], wrong[i+1] = wrong[i+1], wrong[i]
    reject(b"".join(wrong))
# Every hex digit in the non-layout golden data changed independently.
for i in (2, 3, 6, 7, 8, 9, 10, 11, 12, 13):
    for j in range(8, 40):
        wrong = lines[:]
        s = bytearray(wrong[i])
        s[j] = ord("1") if s[j] == ord("0") else ord("0")
        wrong[i] = bytes(s)
        reject(b"".join(wrong))
for status in (3, 4, 5, 6):
    spoof = f"BXH4 END {status:02x}\n".encode()
    reject(b"".join(lines[:-1]) + spoof)
reject(raw + b"\n")
reject(raw + b"\xff")
reject(b" " + raw)
reject(raw.replace(b"\n", b"\r"))
reject(raw * 2)
reject(raw, "big" if result["endian"] == "little" else "little")
reject(raw, None, 8 if result["pointer_bytes"] == 4 else 4)
# Invalid layout and workload sizes.
wrong = lines[:]
wrong[1] = wrong[1][:8] + b"42584131010208080008080818040810\n"
reject(b"".join(wrong))
wrong = lines[:]
wrong[4] = wrong[4][:8] + b"42585031010000000000000000000c20\n"
reject(b"".join(wrong))
# Earlier captures remain explicitly versioned, never v4 evidence.
legacy1 = b"".join(lines[:9]+lines[-1:]).replace(b"BXH4", b"BXH1")
legacy2 = b"".join(lines[:12]+lines[-1:]).replace(b"BXH4", b"BXH2")
# v3 uses the same counts but BXC1 magic and direct projection digest.
legacy3_lines = [line.replace(b"BXH4", b"BXH3", 1) for line in lines]
legacy3_lines[12] = legacy3_lines[12].replace(b"42584332", b"42584331", 1)
legacy3_lines[13] = legacy3_lines[13].replace(b"3b7a26495476eafc", b"ded951903295beed", 1)
legacy3 = b"".join(legacy3_lines)
old1 = decode(legacy1, expected_version=1)
old2 = decode(legacy2, expected_version=2)
old3 = decode(legacy3, expected_version=3)
assert old1["version"] == 1 and "motion_ticks" not in old1
assert old2["version"] == 2 and old2["motion_digest"] == result["motion_digest"]
assert "engagement_ticks" not in old2 and "engagement_ticks" not in old1
assert old3["version"] == 3 and old3["engagement_digest"] == "ded951903295beed"
assert "selection_digest" not in old3
for old, version in ((legacy1, 1), (legacy2, 2), (legacy3, 3)):
    reject(old, None, None, 4)
    reject(raw, None, None, version)
    reject(raw.replace(b"BXH4", f"BXH{version}".encode()))
    reject(old.replace(f"BXH{version}".encode(), b"BXH4"))
# Reject mixed prefix even with unchanged lengths and values.
wrong = lines[:]
wrong[12] = wrong[12].replace(b"BXH4", b"BXH3")
reject(b"".join(wrong))
# Both control record magic and digest are tied to the version.
reject(raw.replace(b"42584332", b"42584331"))
reject(raw.replace(b"3b7a26495476eafc", b"ded951903295beed"))

# Independent scheduler/perception simulation: no C++ projection or bridge.
# Derive the exact engagement trace from rotating budget slots, lifecycle,
# observation phases and the table of expected abstract controls.
from collections import Counter
counts = Counter()
digest = 14695981039346656037
selected_digest = 14695981039346656037
scenario = 0
for n in (1, 8, 32, 64, 128):
    for budget in (1, max(1, n//4), n):
        scenario += 1
        cache = [None]*n
        cursor = 0
        for tick in range(256):
            available = [(tick+i*3)%47 != 13 for i in range(n)]
            for i, live in enumerate(available):
                if not live:
                    cache[i] = None
            for _ in range(budget):
                i = cursor
                cursor = (cursor+1)%n
                if available[i]:
                    cache[i] = ((tick//23+i)%5, tick)
            for i, live in enumerate(available):
                if not live:
                    counts["unavailable"] += 1
                    continue
                if cache[i] is None or cache[i][0] != 3 or tick-cache[i][1] >= (n+budget-1)//budget:
                    continue
                counts["engagement"] += 1
                mode = (tick+i*3)%8
                visible = (tick//23+i)%5 == 3
                key, yaw, pitch, activate = (0, 0), 0, 0, 0
                if not visible or mode == 0:
                    gate = 6
                elif mode in (1, 2):
                    gate = 7
                else:
                    key = (5000+i, 1+tick//23)
                    gate, yaw, pitch, activate = {
                        3:(8,0,0,0), 4:(9,8192,-257,0), 5:(9,0,-8192,0),
                        6:(10,0,0,0), 7:(11,0,0,1)}[mode]
                counts[gate] += 1
                for word in (scenario,i,tick,gate,*key,yaw&65535,pitch&65535,activate):
                    for byte in word.to_bytes(8, "little"):
                        digest = ((digest ^ byte)*1099511628211) & ((1<<64)-1)
                # Independent mode/rank oracle for selected claims: blocked
                # candidates are absent; alternate wins only on lower cost.
                selected_gate = 6 if gate == 7 else gate
                selected_key = key
                if key[0]:
                    counts["selected"] += 1
                    if (tick+i)%3 == 0:
                        selected_key = (6000+i, key[1])
                        counts["alternate"] += 1
                for word in (scenario,i,tick,selected_gate,*selected_key,yaw&65535,pitch&65535,activate):
                    for byte in word.to_bytes(8, "little"):
                        selected_digest = ((selected_digest ^ byte)*1099511628211) & ((1<<64)-1)
assert counts["unavailable"] == result["motion_unavailable"]
assert counts["engagement"] == result["engagement_ticks"]
assert counts[9] == result["aim_controls"] and counts[11] == result["action_controls"]
assert counts["engagement"]-counts[9]-counts[11] == result["engagement_holds"]
assert 3*256*sum((1,8,32,64,128))-counts["unavailable"]-result["motion_claims"]-counts[9]-counts[11] == result["neutral_controls"]
assert f"{digest:016x}" == old3["engagement_digest"]
assert f"{selected_digest:016x}" == result["selection_digest"]
assert (counts["selected"], counts["alternate"]) == (14935, 4964)
print(f"PASS: actual hosted report, CRLF, independent engagement/selection oracle and {rejects} malformed captures rejected")
