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
and the x86-64 freestanding adapter audit passed locally. CI results will
be recorded separately.

## Next
I0 still needs permission-compatible evidence for local server admission,
actual actor/view/goal observations, correct game input semantics and
independent application readback. H0 needs the existing dependency/lifecycle
and launcher review. Neither is resolved by synthetic local controls.
No hardware execution, game content redistribution or actual title
interface was added.
