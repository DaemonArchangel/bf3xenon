# M3m — View-relative motion and explicit neutral control

The M3l route follower emits normalized, abstract planar world-space direction.
A future provider cannot safely reuse that direction as local input when the
actor's view changes. It must also stop requesting move axes when policy,
localization, assignment or view no longer supports movement. This milestone
addresses that independent piece, not any actual title API.

## Interface and invariants

- `ViewSample` binds a fresh planar forward vector and independently observed
  current goal assignment to session, bridge epoch, tick and actor generation.
  Provider obtains actor/view/assignment at the current application boundary;
  epoch is a binding token assigned on acquisition, not proof of freshness.
  Never restamp an old sample or derive live assignment from the pending request.
- `MotionBridge::project_control` verifies the exact published route record.
  A valid active actor receives a movement request or explicit zero axes.
  For moving records, a changed assignment, a revoked goal or an unknown
  heading yields neutral. Malformed known heading, wrong identity, stale
  epoch/tick or unavailable actor rejects and clears output. No controllable
  actor is assumed for generation zero. Other nonmoving gates yield zero.
- Local forward is the dot with the observed forward vector; local lateral
  is the dot with its positive 90-degree perpendicular in the abstract
  planar coordinate convention. Rescale both with a common denominator so
  the max-axis magnitude is retained, with defined truncation toward zero.
  The bounded signed 64-bit integer arithmetic needs no float, heap, lookup
  table or new persistent bridge state. This is not a physical analog-stick
  transfer function or a conversion into Frostbite/control structures.
- `claim_control` validates the current published record and recomputes
  projection with fresh live view/assignment at application time; candidate
  identity, gate and both axes must agree. Both original and projected claims
  share the existing per-actor once-only ledger. A claimed zero is just as
  final as a claimed move; no automatic retry. If a nonclaimed move is no
  longer valid, an explicit neutral projection may instead be claimed, using
  the fresh live observation. A projection alone is not a claim.
- A claim is only a local authorization, never an input-application receipt.
  When an actor retires or the bridge faults, an actual provider must perform
  its verified cleanup/release path; do not infer success from zero axes or
  send input to generation zero. No title-specific actor identification,
  view transforms, delivery, effect tracking, look/aim or engagement is
  implemented here.

## Local evidence
The focused regression runs 48 nonzero world vectors by 48 nonzero view
vectors, including cardinal, diagonal, tiny and maximum components. An
independent rational-interval oracle checks exact truncation and sign,
both axes and preservation of maximum magnitude, without reusing the
projection division. Additional checks cover positive heading scale,
malformed views including signed limits, changed heading/assignment,
lost heading, retired goal, altered output, old tick/epoch/actor,
restarted bridge, neutral claims and duplicate cross-API claims.

| Synthetic workload | Verified value |
| --- | ---: |
| Exact focused projections | 2,304 |
| Integrated sessions | 15 |
| Integrated ticks | 3,840 |
| Policy decisions | 74,403 |
| Claimed local motions | 5,450 |
| Claims on ticks without a new policy decision | 698 |
| Rejected duplicate movement claims | 5,450 |
| Claimed explicit neutral controls | 169,672 |
| Unavailable slots (projection/claim rejected) | 3,822 |
| Stall holds | 0 |
| Original M3l digest | `36e2a94ef6a407e2` |

The shared motion workload now checks an independently selected cardinal
view per live actor/tick, computes the expected local axes by sign and
permutation, claims the projected control, rejects duplicates and updates
the synthetic point plant after a successful movement claim. Every live
nonmoving slot claims an explicit neutral control, every unavailable slot
rejects. All counts including neutral claims must match the local golden.
The BXH2/BXM1 wire schema and previous digest are preserved; a consistent
legacy capture does not by itself identify this source revision or establish
the additional internal checks ran. Use the exact CI/build identity.
The native candidate and freestanding adapter object audits require the
new function symbols. No actual console test or native timing.

`make -j2 test`, `make test-json`, `make bench`, `make adapter-object`
and the x86-64 freestanding adapter audit passed locally. A separate host
NDEBUG, freestanding, no-exceptions/no-RTTI build emitted the same BXH2 bytes
as M2k, after executing the new internal checks.

## Verified CI
Source commit [65f98c8](https://github.com/DaemonArchangel/bf3xenon/commit/65f98c86781f8b9f59f28592f697eb7b127086d9):
all six CI jobs passed ([GCC/Clang/PPC32/PPC64](https://github.com/DaemonArchangel/bf3xenon/actions/runs/53150347824),
[pinned Xenon workload](https://github.com/DaemonArchangel/bf3xenon/actions/runs/53150347828),
[native Free60 compile and static audit](https://github.com/DaemonArchangel/bf3xenon/actions/runs/53150347843)).
Both big-endian Linux jobs report 2,304 rationally checked projections,
169,672 neutral claims, 5,450 movement claims, and unchanged original
digest. The pinned original adapter object reports only memcpy/memset
runtime helpers, no writable static state. Native compile, required symbols,
ELF allocated-section conversion, exact original bitmap and link-map audit
passed. Static load extent is 393,728 bytes, up 4,096 from M2k; not actual
runtime peak memory. Comparing the CI JSON map summaries, every selected
archive member list and allocated member byte count matches M2k exactly;
22 direct objects, unchanged archive dependencies. Map SHA-256:
`1bc247c6cf0344657dcf82f0a5dd8eb14a0c189d498a921d36bafab2db462ec9`.
No native execution or distribution.

## Next
I0 still needs permission-compatible evidence for local server admission,
actual actor/view/goal observations, correct game input semantics and
independent application readback. H0 needs the existing dependency/lifecycle
and launcher review. Neither is resolved by synthetic local controls.
No hardware execution, game content redistribution or actual title
interface was added.
