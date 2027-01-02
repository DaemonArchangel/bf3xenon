# Roadmap and evidence gates

Objective from the repository's original README: bots for BF3 on Xbox 360.
Working assumption: offline/local bot research, no live service modification.
All milestones distinguish independent prototypes from validated title support.

## M0 — intake and independent foundation (local complete)
- Fingerprint all eight files without modifying them; identify duplicate payloads.
- Establish repository layout, C++17 inspector, synthetic tests and CI.
- Implement a deterministic, allocation-free reference bot decision policy on
  synthetic observations, independent of any retail title.
- Exit gate: all eight inputs inspect, four payload groups, malformed fixtures
  rejected, reference decisions correct, evidence and handoff published.

## M1 — metadata and AI prototype hardening (local complete)
- Add structured machine-readable reporting and bounded-memory batch comparison.
- Expand malformed-input and deterministic mutation coverage. Prove portable
  builds and run sanitizers; avoid retail inputs in public CI.
- Add an original simulation/test harness for observation and intent contracts,
  time-sliced decisions, per-agent state and deterministic replay.
- Exit gate: reproducible synthetic scenarios and timing measurements with an
  explicit update budget, no claim of retail runtime integration.
- Results: [M1 validation](../analysis/M1-validation.md). Native console validation remains M2.

## M2 — architecture validation (hardware deferred)
- M2a: original snapshot wire format, bounded SPSC queue, endian/ABI probe and
  cross-target Linux PowerPC QEMU jobs. See [M2a validation](../analysis/M2a-portability.md).
- M2b: integrated original observation/queue/scheduler pipeline, bounded
  ingress and backpressure, fault rejection and golden full-sequence replays.
  [M2b results](../analysis/M2b-pipeline.md).
- M2c: concurrent injected-fault recovery against the existing full-sequence
  goldens; stopped-world lifecycle and reconfiguration testing across every
  synthetic population size and health threshold.
  [M2c results](../analysis/M2c-recovery.md).
- M2d: independent pipeline workload profiles with exact transport/work
  reconciliation, local ABI memory budget, stage latency quantiles, and
  controlled/concurrent backpressure diagnostics. CI reports remain host-side.
  [M2d results](../analysis/M2d-workload-profile.md).
- M2e: audit public toolchain and create a freestanding architecture probe;
  verify canonical bytes, integer/atomic primitives, ELF/symbol layout and
  mixed-width static codegen. [M2e evidence](../analysis/M2e-toolchain.md).
- M2f (candidate compile/link passed): independent callable link experiment and separate public
  toolchain metadata discovery; [M2f evidence](../analysis/M2f-link-and-toolchain.md).
  Local and all CI static link audits pass. Pinned public Xenon GCC 16.2.0
  candidate compiled and linked the original probe; upstream provenance is
  unsigned, so full source-level reproducibility remains unverified. No native
  execution claim.
- M2g (passed): versioned bounded diagnostic/replay record format, exact
  replay fingerprint and malformed-input coverage, transport-neutral report
  decoding. Exit: identical clean/fault traces across host and PPC CI with
  bounded memory and deterministic error behavior.
- M2h (in progress): [integrated BXP1 workload probe and compiler gate](../analysis/M2h-workload-probe.md);
  original integrated diagnostic replay, target static link (no unresolved
  symbols), host regression batch and static resource report passed. Continue
  reproducible independent test package/checksums and a minimal physical test
  checklist. Exit: all actionable host-side checks complete or documented
  with remaining independent work addressed. A package is not proof of boot.
- M2i (host runner and actual native compile/static ELF audit passed): [standalone native candidate preparation](../analysis/M2i-native-candidate.md).
  Original bounded bulk BXH1 runner, strict host report decoder, ELF
  conversion audit and separate pinned public Free60 source/CRT build
  workflow. No binary publication or physical execution. H0 remains open
  pending linked-dependency review, launcher verification, and confirmation of
  new candidate builds after source changes.
- M2j: [actual native dependency review](../analysis/M2j-native-dependency-review.md).
  Native standalone ELF compile/static audit passed; archive selections and
  retained allocated bytes correlated with actual ELF receipt. Replace the
  upstream GPL-identified diagnostic font in the isolated SDK copy with
  independently authored glyphs; local generation and map tests pass.
  New font candidate compile, link-member and exact font-byte checks passed
  (190feb6, all six CI jobs green); packaging notices, startup/exit review
  and existing launcher still open.
- M2k (host and native compile/static audit passed): [integrated standalone motion workload](../analysis/M2k-integrated-native-probe.md).
  Shared original fixture exercises 15 synthetic sessions, sparse policy,
  actor replacement, route planning and once-only movement claims inside
  the standalone candidate. BXH2 captures the exact prior M3l digest and
  counters; version 1 is still decodable but not accepted as new evidence.
  All six CI jobs green on 70c6a75; archive selections unchanged from M2j.
  H0 follow-up remains required.
- Owner directive: maximize and exhaust feasible host-side development and
  validation before requiring any physical Xbox 360 test. CI is Linux GCC,
  Clang (ASan/UBSan/TSan), PPC32 and PPC64 QEMU. Linux PPC execution does not
  validate the actual console ABI or hardware timings.
- Host-side public toolchain research, preparation of independent original
  probes, static endianness/alignment/ABI checks, synthetic load profiling,
  and test documentation remain in scope wherever feasible without a console.
- Hardware boundary: name the unresolved console-specific question, explain
  why host/static checks cannot resolve it, and define the smallest
  physical test and expected result. Report when remaining work truly needs
  that evidence; do not wait for a permission gate to continue host work.
- Owner decision: no Xenia or game emulation; real Xbox 360 is the sole runtime
  platform. See [bulk physical test gates](PHYSICAL_TEST_GATES.md). Linux PPC
  QEMU remains only an ISA/ABI proxy for original code.
- Physical phase: use original synthetic workloads to measure CPU/memory
  budgets on a suitable development console. Actual console execution can
  occur when the owner has physical access.
- Exit gate: verified console-run original probe, measured behavior under load.

## M3 — offline bot feasibility review (in progress)
This review can run in parallel with remaining M2 preparation. No unsupported
title-specific integration claims.
- M3a: [public interface evidence and independent MatchProvider adapter](../analysis/M3a-interface-evidence.md),
  bounded capability/roster/tick validation and mock command delivery; host
  and cross CI green, pinned Xenon adapter compile audit passed. No concrete game provider.
- M3b (passed): metadata-only capture/compare utility and read-only owner disc
  path/size listings received; investigate the documented public community
  leads in M3a (console revival and PC bots), without assuming offline or API
  support; permission-compatible interface
  evidence; require a concrete local-session/authority provider before
  claiming game integration.
- M3c (local validation passed): [archive evidence and provenance](../analysis/M3c-archive-evidence.md).
  Owner ZIPs compared without extraction; campaign metadata ZIP includes
  multiplayer extras. Shared bundles match and the two different files vary
  only in 20 leading bytes each; their meaning is unknown. No runtime provider
  or mode selection established. ZIP audit and inventory coverage tests use
  synthetic files only.
- M3d (local validation passed): [provider contract v2](../analysis/M3d-provider-contract.md)
  removes roster enumeration order assumptions and validates complete, matched
  delivery receipts. Uncertain acceptance faults without retries. Independent
  tests pass; real authoritative provider still unverified.
- M3e (local validation passed): [actor lifecycle and generation-addressed delivery](../analysis/M3e-actor-lifecycle.md).
  Generic provider v3 validates instance identity, suppresses unavailable
  slots, requires empty tick receipts and rejects stale generations. Provider
  must check instance identity at application; real authority remains unverified.
- M3f (local validation passed): [provider conformance harness](../analysis/M3f-provider-conformance.md)
  validates session admission, exact acknowledged event readback and cleanup
  using a separate witness, without changing the provider v3 contract.
  Actual provider/witness independence, local authority and effects unverified.
- M3g (local validation passed): [outer export-declaration evidence](../analysis/M3g-export-evidence.md).
  Nonzero security export-table field in three module families across both
  discs, none declares the optional named-export directory. No decoded
  exports or verified callable API. Seek permission-compatible interface
  documentation before any actual integration; hardware alone is not an interface.
- M3h: [community leads and PC bot-system reference](../analysis/M3h-community-evidence.md).
  Owner-relayed console-hosting/artificial-player report is promising but not
  independently verified; full offline admission remains unknown. Battl3Bots
  documents PC dedicated-server behavior, uses 32-bit Windows DLLs, and has
  no identified explicit reuse license. No imports or porting assumptions.
  Prioritize shareable console interface documentation and the offline
  lifecycle/control/readback gates, and independent original navigation work
  where useful on hosts.
- M3i (host validated): [independent bounded route planner](../analysis/M3i-route-field.md).
  Shared reverse distance field, incremental work budget, deterministic
  shortest paths, fail-closed graph/goal invalidation, and independent
  all-pairs oracle; 6,108 fields and 142,788 verified start/goal queries.
  No source map, geometry, route survey, title provider or movement API.
  Continue original navigation-to-control contract and shared destination
  field management as useful, while prioritizing real provider evidence.
- M3j (host validated): [independent route-to-motion control](../analysis/M3j-route-follow.md).
  Coherent graph/coordinate revisions, fixed-point directional intents,
  actor/tick binding, explicit localization, stall detection and safe
  terminal/replan gates. 48 synthetic sessions and 137,907 observations;
  existing provider and wire contracts unchanged. Planar abstract motion
  only; actual traversability, localization and control API unknown.
  Prioritize offline provider evidence and prepare H0 independently.
- M3k (host validated): [bounded shared destination scheduling](../analysis/M3k-goal-pool.md).
  Four concurrent destination reservations, duplicate request sharing, one
  aggregate planning budget, persistent round-robin, and explicit stale-ticket
  invalidation. 736 completed fields and 150,190 oracle-matched queries.
  No game geometry, objective selection, title actor binding or runtime
  integration. Prioritize the native probe CI/H0 and real provider evidence.
- M3l (host validated): [time-sliced policy to fresh movement](../analysis/M3l-motion-bridge.md).
  Complete per-tick localization, bounded policy lifetime, explicit
  destination mapping, session/actor/goal checks, and one-shot movement
  claims. 15 integrated synthetic MatchAdapter sessions (3,840 ticks),
  5,450 movement claims including 698 without a new policy decision.
  No concrete game provider, actual input conversion or effect readback.
  Native candidate CI now retains bounded linker-map text for H0 review.
- M3m (host/PPC and native compile/static audit passed): [view-relative movement and neutral control](../analysis/M3m-local-control.md).
  Project fresh world direction into an independently supplied planar view
  basis; require current session/epoch/tick/actor and live goal assignment.
  Explicit zero-axis requests for valid live actors when movement is not
  authorized; shared once-only claim ledger including the old motion API.
  2,304 exact projection vectors and 169,672 neutral-control claims in
  the integrated standalone workload. All six CI jobs passed on 65f98c8;
  native linked archive selection and retained bytes unchanged from M2k.
  No title input conversion, aim,
  firing, delivery, cleanup implementation or physical readback yet.
  Continue independent control/perception work only where useful, alongside
  the H0 and documented actual offline provider evidence gates.
- M3n (host/PPC and native compile/static audit passed): [independent engagement control](../analysis/M3n-engagement-control.md).
  A fresh authorized engage policy can project normalized look corrections
  or an exclusive one-tick activation request for an eligible observed
  target; no implicit target acquisition, game angle/input mapping or actual
  firing. Revalidate target identity, visibility, readiness and control at
  claim, including controlled-roster target generation. 450 focused
  projections, 26,311 integrated engagement ticks, 6,031 look corrections,
  2,951 activation claims, 17,329 engagement holds. BXH3 adds separately
  verified BXC1 control counters and digest. All six source CI jobs passed
  on b1b16f1; native archive selections unchanged from M3m.
  Continue I0/H0 and original
  provider-independent selection/perception and actual effect evidence.
- M3o (host/PPC and native compile/static audit passed): [deterministic target selection](../analysis/M3o-target-selection.md).
  Bounded complete candidate frame, duplicate/self/malformed rejection,
  current controlled-roster target generation, deterministic ranking, fresh
  reselect on the shared one-shot claim path. 5,040 list permutations and
  26,311 perceived engagement claims (14,935 selected, 4,964 alternatives).
  BXH4/BXC2 encodes the actual selected-control digest without a larger
  screen capture. All six source CI jobs passed on 0e62486; native linked
  archive selections unchanged from M3n. Actual perception enumeration/geometry and provider
  delivery/readback remain unknown; prioritize documented I0 and H0.
  Prioritize actual console interface evidence and native CI.
  [Portability follow-up](../analysis/M3l-portability-followup.md): GCC/Clang/
  PPC32 and native compile passed; PPC64 failure at valid configuration
  initialization addressed with const-reference boundary and local tests.
  Follow-up ba2ff8e all six CI jobs green; PPC64 fixed for tested workloads.
- Determine what is actually known versus unverified about title interfaces,
  multiplayer authority, AI navigation, local match and lifecycle capabilities.
- Assess whether documented, permission-compatible interfaces exist for adding
  independent behavior without reconstructing game content.
- Exit gate: an evidence-backed go/no-go decision for offline integration,
  distinguishing synthetic AI from in-game validation.

## Owner decisions
Offline scope is a working assumption based on the repository objective; no
console deployment has been performed. Project license remains undecided.
No modification of retail XEX files or copyrighted gameplay reconstruction is
part of this checkpoint.

- M2l: [native lifecycle review and provenance correlation](../analysis/M2l-native-provenance.md).
  Identify every actual loaded original/SDK/compiler input, verify output
  receipts and 18 pinned public source blobs. No candidate binary upload.
  Upstream normal exit may reload XeLL/reboot/stop; actual installed loader
  compatibility, runtime source/notice provenance and H1 execution remain
  unverified. The real I0 provider gate is independent.
