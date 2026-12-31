"""Exercise the actual hosted report and adversarial capture mutations."""
import pathlib
import subprocess
import sys
from verify_standalone_report import decode

probe = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "build/test-standalone")
raw = subprocess.check_output([str(probe.resolve()), "--report"], timeout=30)
result = decode(raw)
assert result["result"] == "report_consistent" and result["version"] == 2
assert result["motion_ticks"] == 3840 and result["motion_digest"] == "36e2a94ef6a407e2"
assert decode(raw, expected_version=2) == result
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
for i in (2, 3, 6, 7, 8, 9, 10, 11):
    for j in range(8, 40):
        wrong = lines[:]
        s = bytearray(wrong[i])
        s[j] = ord("1") if s[j] == ord("0") else ord("0")
        wrong[i] = bytes(s)
        reject(b"".join(wrong))
for status in (3, 4, 5, 6):
    spoof = f"BXH2 END {status:02x}\n".encode()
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
# Legacy captures remain decodable only as v1, never as v2 evidence.
legacy = b"".join(lines[:9]+lines[-1:]).replace(b"BXH2", b"BXH1")
old = decode(legacy, expected_version=1)
assert old["version"] == 1 and "motion_ticks" not in old
reject(legacy, None, None, 2)
reject(raw, None, None, 1)
reject(raw.replace(b"BXH2", b"BXH1"))
reject(legacy.replace(b"BXH1", b"BXH2"))
print(f"PASS: actual hosted report, CRLF, exact goldens and {rejects} malformed captures rejected")
