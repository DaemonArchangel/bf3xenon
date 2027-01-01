# M3o — Deterministic bounded target selection

M3n accepted an externally selected target. M3o adds selection from a
provider's fresh bounded candidate list and integrates it into the existing
one-shot engagement-control path, preserving the independently authored
motion and direct-projection baselines. No retail title interface is used.

## Contract
- PerceptionFrame binds a borrowed immutable candidate list to the live
  observer session, bridge epoch, tick and actor generation. Capacity 128,
  not a title population guarantee. The provider reconciles its complete
  list, handles actual observations and never silently truncates oversized
  input. Empty list explicitly means no candidates. The caller owns valid
  memory for count entries during the synchronous call; no storage is
  retained or allocated.
- Reject wrong observer identity/time, null nonempty or oversized list,
  empty/partial/self keys, missing generations, duplicate slots (even
  hidden or distinct generations) and out-of-range known aim errors on
  visible eligible observations. No partial result. Hidden, ineligible,
  or stale controlled-roster generations cannot win. External actor
  identity/eligibility still depends on actual provider readback.
- Rank eligible candidates by known aim first, smaller provider-supplied
  abstract range cost, smaller maximum absolute known aim error, and lower
  slot ID. Readiness does not affect rank. No target memory, omniscient
  search, physical distance calibration, title geometry or automatic
  tracking. Byte-index binary insertion detects duplicate keys with bounded
  scratch space while preserving any input order.
- Only an authorized engage policy may select. project_perception ignores
  a preselected target in ViewSample and uses the fresh selected one.
  claim_perception reselects from an independent refreshed list and
  recomputes controls; same current record and effective identity/axes/
  gate/activation must agree. Shares ledger with both preexisting claim
  paths. No target or lost visibility cannot activate; malformed input
  rejects and clears projection. Actual control release/effect is still
  the provider's responsibility.

## Local regression
7-candidate all-permutation check (5,040 cases), full reverse 128-entry list,
duplicate at last element, rank precedence, hidden/unknown/stale candidates,
bad frame/keys/errors, empty list overriding the preselected target,
controlled-target retirement/replacement, changed rank/readiness on claim,
expiration and shared-claim rejection.

| Integrated synthetic evidence | Value |
| --- | ---: |
| Sessions / ticks | 15 / 3,840 |
| Motion claims | 5,450 |
| Perceived engagement claims | 26,311 |
| Eligible target selections | 14,935 |
| Better-cost alternatives selected | 4,964 |
| No eligible target | 11,376 |
| Look correction claims | 6,031 |
| Activation claims | 2,951 |
| Engagement holds | 17,329 |
| Neutral control claims (all policy modes) | 160,690 |

The shared workload still checks the exact M3n direct-projection mode
oracle (digest ded951903295beed) without claiming it for engagement.
It builds an independent 3/4-candidate list with two invalidated low-cost
decoys and a same-aim alternative. The alternative wins only on a strictly
better range rank, stable lower-ID wins on ties, hidden/ineligible targets
are omitted. Every engagement tick claims through the selected path,
rejecting both duplicate perceived and competing direct claims. No
actual control delivery or effect was performed. Independent Python
rotating-scheduler/perception/rank simulation derives the same counters
and selected control digest 3b7a26495476eafc. Original motion digest
36e2a94ef6a407e2 remains unchanged.

## Capture
BXH4 keeps the same bounded 15 lines/556 LF or 571 CRLF bytes/576-byte
decoder bound as BXH3. BXC2 replaces BXC1 with the same five counts and
the actual selected-engagement digest, not the old direct-projection
digest. Both old and new digests are internally checked. v1/v2/v3 remain
decodable as strictly distinct historical formats; current CI requires
v4 and rejects mixed versions, old magic or digest in a new capture.
The screen guard remains 41 columns and 17 rows; render and console
runtime unverified. Symbol audit requires selector, perceived projection
and claim in the original native compile and freestanding adapter.
## Verified local and CI results
make -j2 test, make test-json, make bench, make adapter-object and the
x86-64 freestanding adapter audit passed. 948 malformed capture cases
rejected. Separate NDEBUG, freestanding, no-exceptions/no-RTTI host
build produced a byte-identical BXH4 report.
Source [0e62486](https://github.com/DaemonArchangel/bf3xenon/commit/0e62486d5f6332f823114dd382af3ccad2043099):
all six jobs passed ([core GCC/Clang/PPC32/PPC64](https://github.com/DaemonArchangel/bf3xenon/actions/runs/53208085237),
[pinned Xenon workload](https://github.com/DaemonArchangel/bf3xenon/actions/runs/53208085192),
[native Free60 compile/static audit](https://github.com/DaemonArchangel/bf3xenon/actions/runs/53208085130)).
Both big-endian Linux jobs reproduced all 5,040 permutations, counts and
selection digest, with BXH4 decoded. Standalone workspace bytes: 85,752
PPC32 Linux, 90,992 PPC64 Linux and x86-64; not native runtime
measurements. Pinned original adapter object reported only memcpy/memset
runtime helpers, no writable static state. Native compile confirmed the
required symbols, entry and allocated-section conversion, original font,
and link-map correlation. Static native load extent 401,920 bytes, up
4,096 from M3n. Actual CI map summaries match M3n selected and retained
member byte counts for every linked archive exactly (22 direct objects).
No additional linked archive dependencies observed. Map SHA-256:
0e62342c921b89f8ea15d8bef760105aa34a551df8b1eb5ee27c9cc641ec2eed.

## Next
H0 (dependency notices/lifecycle/launcher) and I0 (actual compatible local
authority, lifecycle, perception enumeration and control/readback) remain
open. Candidate enumeration and range/view error derivation in Frostbite
are not implemented here. No hardware execution or binary deployment.
