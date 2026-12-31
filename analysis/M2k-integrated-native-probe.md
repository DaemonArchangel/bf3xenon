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
native runtime result. ## Verified CI result

Source commit [70c6a75](https://github.com/DaemonArchangel/bf3xenon/commit/70c6a75a0a8ca8b9f90c635363cc3ec229bc8bc4):
all six jobs passed ([core GCC/Clang/PPC32/PPC64](https://github.com/DaemonArchangel/bf3xenon/actions/runs/53041309402),
[pinned original workload compile](https://github.com/DaemonArchangel/bf3xenon/actions/runs/53041309336),
[native Free60 compile/static audit](https://github.com/DaemonArchangel/bf3xenon/actions/runs/53041309332)).
Both PowerPC Linux jobs decoded BXH2 and independently reported the exact M3l
digest, 3,840 ticks and 5,450 claims. Standalone workspace sizes: PPC32 85,712
bytes; PPC64 90,944 bytes. A separate local GCC build using NDEBUG,
freestanding, no exceptions and no RTTI emitted a byte-identical host report.

Native compile receipt: linked entry 0x80008f00, converted entry 0x8f00,
single RWE load extent 389,632 bytes (static linked extent, not peak
runtime memory). Entry/symbol/allocated-section conversion, original font
bytes and link-map audit all passed.

Linked SHA-256: `e390ac34946b3e95f2f054dadf5705fbd97c63defc1b246542b2711aba99a177`.
Converted SHA-256: `b4938287afc923687c3f7e68cff7c1493adfbfe2f575f17d56a87293646f8e8b`.
Link-map SHA-256: `73e98ee817b9f4afa98e1a38ef68ddeba14839e2dafe02dd2e05b9db1b84b954`.

Compared the actual CI JSON link-map summaries with M2j
(run 52874880729). All selected member lists and allocated member byte
counts are identical across every archive: Free60 60 selected/25 allocated;
libgcc 3/3; Newlib libc 72/55; libstdc++ and libm zero. The four additional
direct objects are goal_pool, match_adapter, motion_bridge, and motion_probe;
direct object count increased from 18 to 22. No additional linked archive
dependencies were observed. H0 remains unresolved for the existing retained
dependencies and lifecycle. No binary published.

## Remaining
H0 (linked dependency provenance/notices, upstream lifecycle and compatible
launcher), H1 (approved actual native execution and capture), and H2
(native timing) remain distinct. I0 still requires documented compatible
actual local authority, actor lifecycle, observations, controls and readback;
the original synthetic point plant is not Frostbite 2 or proof of offline
match admission. No hardware execution or deployment requested.
