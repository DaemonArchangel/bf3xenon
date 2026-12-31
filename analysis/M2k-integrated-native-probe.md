# M2k — Full original motion pipeline in the standalone probe

## Change
Promote the existing M3l point-plant regression to a single shared original
freestanding runner, also linked into the native standalone candidate. It
runs the actual MatchAdapter, GoalPool, MotionBridge and RouteFollower with
15 synthetic sessions (1/8/32/64/128 slots, 3 decision budgets each, 256
ticks/session). The fixture observes actors in reversed roster order, reports
retirements and replacements, varies policy, budgets planning, verifies each
claim, rejects a duplicate, then updates the independent synthetic point
plant for the next observation. No game interface is present. Workspace is
caller-owned, not dynamically allocated; the native main retains it in static
storage. Failure checks use explicit conditions, not assertions compiled out
of the standalone candidate. A failed callback faults and stops without
retrying delivery. The existing focused host-only fault tests remain.

## Local results

| Original synthetic evidence | Value |
|---|---:|
| Sessions | 15 |
| Integrated ticks | 3,840 |
| Policy decisions | 74,403 |
| Claimed motions | 5,450 |
| Claims without a new decision | 698 |
| Duplicate claims rejected | 5,450 |
| Arrival holds | 73,324 |
| Unavailable slots | 3,822 |
| Stall holds | 0 |
| M3l canonical digest | `36e2a94ef6a407e2` |

`make -j2 test`, `make test-json`, and `make bench` pass locally. GCC x86-64
standalone workspace size is 90,944 bytes (not a native memory measurement).
The same workspace produces identical captures, including when reused after
a stopped session.

## Capture format
BXH2 preserves the A0–A2, W0–W3 and N0 chunks from BXH1 and adds M0–M2.
BXM1 is 48 bytes: magic, nine big-endian uint32 counters in the order shown
above, followed by a big-endian uint64 digest. No pointers or host structure
layout are serialized. The complete successful report is 13 lines / 474 LF
bytes (487 CRLF). A motion check failure ends with `BXH2 END 06` without
M chunks. Each line is bounded to 41 bytes; the display requires 41 columns
and 15 rows. Sink failures stop immediately, including failure at any of the
new M lines. Decoder preserves explicit version-1 legacy compatibility and
requires version 2 in current CI. Exact goldens and malformed, mixed-version,
and downgrade frames are checked (785 rejected mutations locally).

The native compile workflow now copies/links the shared runner, adapter,
goal pool and motion bridge and requires their actual symbols in the
linked candidate, in addition to architecture/workload, entry, section
conversion and original bitmap font checks. Static evidence is not a
native runtime result. CI results for this change will be recorded separately.

## Remaining
H0 (linked dependency provenance/notices, upstream lifecycle and compatible
launcher), H1 (approved actual native execution and capture), and H2
(native timing) remain distinct. I0 still requires documented compatible
actual local authority, actor lifecycle, observations, controls and readback;
the original synthetic point plant is not Frostbite 2 or proof of offline
match admission. No hardware execution or deployment requested.
