# M3n — Independent look and engagement control

This extends the original generic movement control path, not the retail
title. Prior engagement intents produced only neutral controls. An authorized
engage intent can now request abstract view correction or a single-tick
activation with a fresh eligible target observation.

## Contract

- The provider supplies target identity (slot/generation), visibility,
  opponent eligibility, known relative view error, and action readiness
  in a ViewSample bound to session, epoch, tick and live actor. No target
  acquisition, prediction, game-specific geometry, weapon behavior,
  physical angles or actual engine input fields are assumed.
- A valid current non_navigation/engage policy is necessary. Empty key
  yields target_missing; malformed or self key rejects. Hidden/ineligible
  or retired/replaced controlled-roster target yields target_blocked. For
  external targets the provider must attest current identity; a claim is
  not an authentication mechanism. Missing aim yields aim_missing and no
  look or activation. Error values are checked only when relevant.
- The independent original normalized axes use a configurable inclusive
  deadband and bounded signed correction, copied at start. Synthetic default
  deadband 256 and max correction 8192 are **not calibrated controller
  units**; no game transfer function has been verified. Both errors inside
  tolerance and independently observed readiness yield a one-tick activation
  request; aim correction is exclusive with activation. Not ready yields
  action_waiting. No movement when engaging, no look/activation when moving.
- Claim recomputes with independently refreshed view and target observation,
  checks both actor generations (controlled roster targets), target key,
  gate, movement, look and activation against the original latest record.
  Neutral, move, look and activation share the same per-actor/tick ledger.
  Retired actor cannot claim; stop/fault/restart revoke earlier published
  output. No implicit retry, sustained input or externally confirmed effect.
  Actual provider must safely release controls on lifecycle/failure and
  establish independent application readback.

## Measured local evidence

| Original synthetic metric | Value |
| --- | ---: |
| Focused look/activation boundary projections | 450 |
| Focused view relative movement projections | 2,304 |
| Integrated sessions / ticks | 15 / 3,840 |
| Policy decisions | 74,403 |
| Movement claims | 5,450 |
| Neutral control claims | 160,690 |
| Engagement checks | 26,311 |
| Look correction claims | 6,031 |
| Activation claims | 2,951 |
| Engagement holds (subset of neutral) | 17,329 |
| Unavailable slots rejected | 3,822 |
| Motion digest | 36e2a94ef6a407e2 |
| Engagement digest | ded951903295beed |

Focused tests cover both signs and exact deadband/clamp boundaries, readiness,
unavailable/malformed/self target, target changes, controlled actor retirement
and replacement, stale tick/epoch, altered outputs, expired policy, mixed
movement/engagement exclusion, config bounds/copy and once-only claims.

The shared 15-session integrated scenario generates target observations from
the fresh tick and actor index, not prior policy. It uses a separate expected
mode table, checks every live actor's projected control and duplicate claims,
and preserves the original M3l motion digest. No point-plant locomotion
changes due to look/activation. Engagement digest is FNV-1a over each
authorized engagement record, mixing scenario/index/tick, gate (6 missing,
7 blocked, 8 missing aim, 9 aiming, 10 waiting, 11 ready), target slot/gen,
uint16 look axes and activation, each as eight little-endian bytes. An
independent Python rotating-scheduler/lifecycle/perception oracle derives
all engagement counts and that digest from the specification, not C++ output.

## BXH3 capture
The new successful capture has 15 lines, 556 LF or 571 CRLF bytes, and the
strict 576-byte input bound. It preserves BXA1/BXP1/BXN1/BXM1 chunks and adds
C0/C1 for a separate BXC1 record (32 bytes: magic, big-endian uint32
neutral/look/activation/engagement-hold/engagement-tick counts, big-endian
uint64 engagement digest). The native display guard is 41 columns, 17 rows;
runtime display compatibility not verified. Earlier BXH1/BXH2 captures
remain decodable only as old evidence; current CI demands version 3.
All 15 sink failures, repeatability, early failure without M/C records,
and 942 malformed captures were checked locally. The new original report
glyph requirement is verified. Matching report means consistency only.

## Verified local and CI results
make -j2 test, make test-json, make bench, make adapter-object and the
x86-64 freestanding adapter audit passed. A separate NDEBUG, freestanding,
no-exceptions/no-RTTI host build produced an identical BXH3 capture.
Source [b1b16f1](https://github.com/DaemonArchangel/bf3xenon/commit/b1b16f146f096d40c642db6c149cddcf8cfe7033):
all six jobs passed ([core GCC/Clang/PPC32/PPC64](https://github.com/DaemonArchangel/bf3xenon/actions/runs/53196038790),
[pinned Xenon workload](https://github.com/DaemonArchangel/bf3xenon/actions/runs/53196038822),
[native Free60 compile/static audit](https://github.com/DaemonArchangel/bf3xenon/actions/runs/53196038851)).
Both big-endian Linux jobs report 450 focused projections and all exact
integrated counts/digests, with BXH3 decoded. Standalone workspace bytes
85,736 on PPC32 Linux, 90,976 on PPC64 Linux and x86-64; not native runtime
measurements. Pinned original adapter object retained only memcpy/memset
runtime helpers, with no writable static state. Native compile verified the
required symbols, entry and allocated section conversion, original font and
link-map correlation. Static native load extent 397,824 bytes, up 4,096 from
M3m. The actual CI map summaries show unchanged selected and retained member
byte counts for every linked archive (22 direct objects). No new archive
dependencies observed. Map SHA-256:
ce2359479f5865aafef5a0408a64b5664def207607840530805f2ba22fae15cf.

## Next gate
Native build remains compile/static-only; no console execution. Actual Frostbite 2 input
mapping, target acquisition/perception, session admission, actor lifecycle
implementation and independent readback remain unresolved, as do H0
packaging/lifecycle and compatible launcher. The activation request has
no actual effect unless a verified game provider implements it.
