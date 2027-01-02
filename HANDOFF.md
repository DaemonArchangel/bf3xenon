# BF3Xenon handoff — 2026-12-30

## Current checkpoint: M2i (standalone native candidate; M3j host controls intact)
- Owner clarified: exhaust all feasible host-side work before the first
  unavoidable physical Xbox 360 test. The owner is away from the console;
  do not await permission to continue host-side work. Report the precise
  hardware-only blocker, exhausted alternatives and minimal requested test.
  Offline bot feasibility research only; no cross-platform game recompilation.
- M0: eight supplied XEX2 files fingerprinted, four stored payload groups.
  [M0 CI](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52001032929).
- M1: original scheduler, metadata tool, JSONL and synthetic benchmarks.
  [M1 CI](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52002664539) green.
- M2a: canonical big-endian snapshot format, original SPSC queue and portable
  probes. [M2a CI](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52007311945)
  all four jobs green, including generic PPC32/PPC64 and macOS. The follow-up
  documentation-only run had macOS cancelled, with unavailable logs; no code
  regression identified.
- M2b: original FramePipeline integrates serialized observations, an
  eight-slot SPSC queue, and scheduler; bounded ingress, backpressure,
  malformed/order/count rejection, strict logical tick agreement and reset.
  13 independent scenarios, 25,088 frames, 537,018 decisions; final-state and
  full-sequence trace goldens asserted; all local optimized tests passed.
  ASan/UBSan (LSan disabled) and separate integrated ThreadSanitizer passed.
  M1 golden digest ce6a390fd9c7d8af preserved, full trace 75e839b64e00a0ae.
- M2b CI verified all four jobs green on Linux GCC/Clang and PPC32/PPC64
  Linux QEMU, with ASan/UBSan and TSan green in Clang.
  [Run 52013135695](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52013135695).
  macOS removed; Clang needs libatomic for atomic lock-free probes.
- M2c: expanded existing pipeline test with 13 concurrent fault-injection
  replays (25,088 recovered frames, 537,018 decisions, 6,702 rejected inputs),
  and 129 stopped-world epochs (4,128 applied frames, 175,291 decisions,
  1,806 invalid resets, 387 deliberately discarded pending frames).
  Every recovery replay preserves all current goldens; every lifecycle step
  matches the serial reference. Local optimized and JSONL tests green.
  [Details](analysis/M2c-recovery.md). All four M2c CI jobs verified green,
  including Clang ASan/UBSan/TSan:
  [run 52018633175](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52018633175).
  No console hardware validation performed.
- M2d: separate pipeline-bench profiles seven workloads in serial, controlled
  burst and threaded modes. Local tests and CSV contract validation green:
  21 profiles, 43,008 frames, 1,376,256 decisions, 10,936,320 wire bytes,
  1,792 controlled full events. Fixed reference goldens match. Host ABI
  pipeline/scheduler/queue sizes 7,368/3,104/4,264 bytes. No runtime struct
  instrumentation; per-stage timing is informational. All CI lanes run
  untimed verification; GCC/Clang upload CSV/text reports, Clang sanitizers
  cover verification. [Details](analysis/M2d-workload-profile.md).
  M2d [52019704994](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52019704994)
  all green; PPC32/PPC64 pipeline object sizes 7,360/7,368 bytes.
- M2e: pinned public Free60 toolchain research and standalone freestanding
  BXA1 architecture probe, with 4,126 arithmetic/primitive test vectors,
  63 rejected bounds, canonical report and overlap checks. Local hosted
  and x86-64 object audit passed; no unresolved runtime/library dependencies.
  Added Linux PPC ELF and symbol auditing plus a 32-bit ABI/64-bit instruction
  static-only CI experiment. [Details](analysis/M2e-toolchain.md).
  All four M2e jobs green: [52020575649](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52020575649).
- M2f: fixed-vector callable entry, audited no-runtime static link experiment,
  separate Free60 registry metadata discovery. Local optimized core/JSONL/bench
  and GCC link audit green; 49 additional rejected entry cases. No native
  compiler or retail runtime verified. [Details](analysis/M2f-link-and-toolchain.md).
  Core [52021432916](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52021432916)
  all green; discovery [52021432878](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52021432878)
  green. Candidate pinned to verified registry manifest identity, with upstream
  OCI provenance statement (unsigned). Isolated candidate compiler experiment
  passed in [52021663042](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52021663042).
  Logs: Xenon GCC 16.2.0; ELF32 BE PPC object and static link at artificial
  entry 0x10228, one RX LOAD, no unresolved symbols. Core
  [52021662989](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52021662989)
  all green. Native execution is still unverified.
- M2g: original BXD1 fixed-width consumer diagnostic records and streaming
  trace contract; canonical vector, 2,048 header mutations, continuation and
  unchanged-state validation, frozen clean/fault trace hashes and direct
  reference comparison. [Details](analysis/M2g-diagnostics.md).
  All four core jobs passed [52022001580](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52022001580).
- M2h.1: original integrated BXP1 callable probe with caller workspace, clean/
  fault replays, rollover, 66 rejected arguments, reusable buffer, guards.
  Local GCC combined relocatable audit: no unresolved names, no writable
  static state; largest individual frame 1,600 bytes, workspace 8,392 bytes
  (host ABI). Separate pinned actual Xenon workload compile/partial-link and
  resource audit added. Core [52023156281](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52023156281)
  and Xenon [52023156343](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52023156343)
  passed. Xenon: 6,228 executable/24 read-only/0 writable bytes, largest
  frame 1,616 bytes, two memory dependencies (memcpy and memset).
- M2h.2: standalone byte primitives, 3,640 renamed hosted test cases, raw
  workspace callable entry + six invalid argument tests, full static link
  local x86-64 pass, no lingering dependencies. Candidate static-link CI
  passed [52023502282](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52023502282).
  Final original static ELF: 6,808 bytes RX load, entry 0x11870, no unresolved
  symbols, dynamic sections or relocations; not a runnable console package. Core
  [52023502305](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52023502305)
  and [primitive 52023502409](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52023502409)
  green. 128 independent host BXP1 invocations green.
  [Details](analysis/M2h-workload-probe.md).

- M3a: [public interface evidence and provider boundary](analysis/M3a-interface-evidence.md).
  Previous documentation-only [52023724983](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52023724983)
  green. New original adapter negotiates capability/version/callback gates,
  validates roster/session/tick and delivers only scheduled intents. Local
  28 mock sessions, 7,168 ticks, 101,376 commands; failure/cleanup tests green.
  Combined host object audit passes. Host/PPC tests and pinned candidate
  compilation passed. Core [52029348954](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52029348954)
  and candidate [52029349027](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52029349027)
  green. Xenon combined object 8,248 executable / 24 read-only / 0 writable
  bytes, largest individual frame 1,632 bytes; two known memory helpers.
  No actual title provider established.
- M3b preparation: metadata-only path/size capture and compare utility with
  strict input validation and synthetic tests. Owner asked for private
  JSONL listings when available; no need for ISO contents or hardware.
  `src/disc_inventory.py capture DIRECTORY` and `compare FIRST SECOND`;
  see M3a report for limitations. Core [52029571095](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52029571095)
  and pinned Xenon [52029571105](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52029571105)
  green. Additional public leads documented: November 2026 Xbox 360
  community online revival announcement (unverified offline/API support)
  and PC Battl3Bots project README. Do not download unverified plugins or
  reuse proprietary binaries/assets. Seek documented permission-compatible
  extension interface; no actual provider established and no contact sent.

- M3c: [owner archive provenance and shared-component comparison](analysis/M3c-archive-evidence.md).
  Four ZIPs read and compared without extraction; CRC and SHA-256 checks
  complete. Campaign TOC ZIP has 16 extra multiplayer paths, while its 29
  expected paths and all 32 multiplayer TOCs match listed sizes. Two shared
  bundles match hashes; layout/init container changes are confined to 20
  leading bytes each, of unknown meaning. No evidence of a callable local
  match provider. New bounded ZIP audit and synthetic regressions, local
  core/JSONL/bench pass. No retail data added to CI or the repository.

- M3d: [provider contract v2](analysis/M3d-provider-contract.md) normalizes
  unordered observations by stable ID, requires explicit complete matched
  delivery receipts and stops without resending uncertain batches. Local
  core/JSONL/bench and freestanding audit passed; 28 mock sessions with
  101,376 validated commands, plus 120 exhaustive permutations/360 commands.
  API version 1 is now rejected. M3c all five CI jobs passed. No actual
  game provider, title ABI or in-game acceptance evidence established.

- M3e: [actor lifecycle and generation-addressed commands](analysis/M3e-actor-lifecycle.md).
  Provider contract v3 rejects missing, stale or reused generations; preserves
  fixed-slot budget and sends only command-addressable instances. Empty
  batches require receipts. Added 28 synthetic lifecycle sessions, 7,168
  ticks, 69,234 checked commands and 32,142 unavailable-slot suppressions;
  all earlier goldens preserved. Local core/JSONL/bench and object audit
  passed. M3d all five CI jobs passed. Actual provider still unverified.

- M3f: [provider conformance and independent readback](analysis/M3f-provider-conformance.md).
  Optional bounded harness works with unchanged provider v3; verifies session,
  roster, exact event readback and cleanup with separate witness. 26 synthetic
  sessions, 3,328 ticks, 37,824 independently read-back events. All local
  regressions and freestanding object audit pass; M3e all five CI jobs green.
  A passing report does not prove witness independence or actual game effects.

- M3g: [read-only export declaration inventory](analysis/M3g-export-evidence.md).
  M3f all five CI jobs green. Eight XEXs parse, four stored payload groups;
  three module families declare nonzero security export-table metadata, no
  named directory declared. No decoded symbol/callable API evidence. Local
  tests pass, including 4,644 additional synthetic header mutations. Owner
  decides no Xenia; [physical test gates](docs/PHYSICAL_TEST_GATES.md) are
  conditional on real interface evidence and owner green light.

- M3h: [community leads and provider evidence](analysis/M3h-community-evidence.md).
  M3g core and candidate CI completed successfully. Reviewed public Battl3Bots
  docs, build metadata and complete file inventory; PC 32-bit DLL target, no
  identified explicit license. Owner-relayed console-hosting and artificial-player
  report is promising but not reproduced; external matchmaking dependency and
  offline admission remain unknown. No mod code/assets/binaries imported.
  README credits the BF3 Resurrection community and SanDiegoLAN.

- M3i: [original bounded route planner](analysis/M3i-route-field.md).
  M3h four core CI jobs all green. Added a 128-node/512-edge shared reverse
  distance field with bounded per-step work and constant-time next-hop
  lookup. Independent Floyd–Warshall oracle: 6,108 completed fields,
  142,788 matched routes, 387,316 checked hops; golden de7167f8fd733355.
  Host field size 4,236 bytes. Local core/JSONL/bench and expanded adapter
  object audit pass; provider v3 unchanged. Pinned Xenon candidate added
  planner to compile audit. No map, movement or game integration.

- M3j: [independent route-to-motion control](analysis/M3j-route-follow.md).
  M3i all five CI jobs green. Original planar fixed-point motion follower,
  graph/goal revisions, actor and tick identity, localization readback and
  stall/replan gates. 48 synthetic shared-plan sessions, 137,907 observations,
  111,522 direction intents, 24,801 localization holds, 11,786 confirmed
  hops, 1,386 arrivals and 198 unreachable; golden 6c2f27dda7bce57b.
  Host plan/follower sizes 5,288/56 bytes. Local core/JSONL/bench and adapter
  object audit pass; no game ABI, collision model or provider implementation.

- M2i: [standalone native candidate preparation](analysis/M2i-native-candidate.md).
  Local BXH1 hosted bulk runner (architecture, twice-replayed workload,
  navigation smoke), 10 lines/351 bytes; 10 rejected sink writes,
  552 corrupted report captures and 602 synthetic ELF pair rejects.
  Upstream Free60 base library/example CI passed at pinned revision; full
  published library image build failed during auxiliary-libs installation.
  Isolated pinned base-library/CRT and original source compile-only workflow
  added; real candidate build not yet verified; text audits only. No console
  package or retail-provider code. M3j CI was still queued at check.

- M3k: [bounded shared destination scheduling](analysis/M3k-goal-pool.md).
  Four fixed destination slots; duplicate request sharing, aggregate
  settlement budget, round-robin, explicit retirement and pool/slot/revision
  tickets. 2,288 calls, 14,554 settlements, 736 completed fields, 150,190
  oracle queries, 445 shared requests; golden 92f0a29203d180ff. 21,200-byte
  local object (four independent WaypointPlans, duplicated graph).
  Local core/JSONL/bench/adapter audits and focused ASan/UBSan passed (LSan
  disabled due to execution-environment ptrace restriction). Added to Linux
  GCC/Clang/PPC CI and pinned Xenon adapter audit. M3j and M2i CI still queued
  when checked; native compilation and H0 remain unverified.

- M3l: [time-sliced policy to fresh movement](analysis/M3l-motion-bridge.md).
  Original MatchAdapter commands and complete fresh navigation samples now
  drive shared-plan followers under bounded decision lifetime, generation,
  session and goal-ticket checks; terminal latching and one-shot claims.
  15 integrated synthetic sessions, 3,840 ticks, 74,403 commands, 5,450
  movement claims (698 without new decisions), 5,450 duplicate claims
  rejected, golden 36e2a94ef6a407e2. 28,480-byte local bridge object.
  Local core/JSONL/bench/adapter and focused ASan/UBSan pass (LSan off for
  execution environment). CI/GCC/Clang/PPC and pinned compile audit wired.
  Native candidate workflow now returns bounded actual linker-map text for
  dependency review, not executables. M3k and earlier candidate CI still
  queued; actual game provider, native compile and H0 remain unverified.

- M3l portability follow-up: [PPC64 failure and native build evidence](analysis/M3l-portability-followup.md).
  M3l GCC/Clang/PPC32/pinned workload/native standalone build passed; PPC64
  failed at the same valid-config initialization as M3j/M2i/M3k. Switch
  FollowConfig call boundaries to const reference and add copy/parameter
  regressions; local goldens unchanged, PPC64 confirmation pending. Native
  text artifact digest verified; real ELF conversion passes (303,616-byte
  load extent). Linked-dependency and launcher review still required; no
  binary publication or execution.

- M2j: [actual native dependency review and original font](analysis/M2j-native-dependency-review.md).
  ba2ff8e all six CI jobs green, including PPC64 correction and native
  compile/static ELF audit. Downloaded text artifact digest verified;
  selected/allocated archive-member counts: Free60 60/25, GCC 3/3,
  Newlib 72/55, libm/libstdc++ 0/0. Actual upstream font data retained;
  its GPL-identified header is replaced by original 95 printable glyphs
  in isolated source copy. 190feb6 all six CI jobs green, exact original
  linked/converted font bytes confirmed; artifact SHA matched and local
  map audit matches CI byte-for-byte. Local parser/glyph tests pass. No binary
  publication or deployment. Dependency notices, startup/exit and launcher
  review remaining; no title provider.

## Reproduction
```sh
make -j2 test
make test-json
./build/test-pipeline
make bench
make pipeline-bench
make arch-object
make arch-link
make workload-object
make workload-link
make adapter-object
python3 tests/audit_workload_object.py build/adapter-core.o x86_64 build/workload --adapter
python3 tests/audit_arch_link.py build/workload-link.elf x86_64 --workload
python3 tests/audit_workload_object.py build/workload-core.o x86_64 build/workload
python3 tests/audit_arch_link.py build/arch-probe-link.elf x86_64
./build/xex-inspect --jsonl /path/to/local/inputs/*.xex
```
Use unchanged local game inputs; never commit them. Expected XEX inventory
is eight successes, zero failures and four unique stored payload groups.

## Read first
AGENTS.md; docs/ROADMAP.md; analysis/M0-xex-feasibility.md;
analysis/M1-validation.md; analysis/M2a-portability.md; analysis/M2b-pipeline.md;
analysis/M2c-recovery.md; analysis/M2d-workload-profile.md;
analysis/M2e-toolchain.md; analysis/M2f-link-and-toolchain.md; analysis/M2g-diagnostics.md; analysis/M2h-workload-probe.md; analysis/M2i-native-candidate.md; analysis/M2j-native-dependency-review.md; analysis/M3a-interface-evidence.md; analysis/M3c-archive-evidence.md; analysis/M3d-provider-contract.md; analysis/M3e-actor-lifecycle.md; analysis/M3f-provider-conformance.md; analysis/M3g-export-evidence.md; analysis/M3h-community-evidence.md; analysis/M3i-route-field.md; analysis/M3j-route-follow.md; analysis/M3k-goal-pool.md; analysis/M3l-motion-bridge.md; analysis/M3l-portability-followup.md; docs/PHYSICAL_TEST_GATES.md;
include/bf3xenon/frame_pipeline.hpp. Raw results in analysis/M2b-host-results.txt.

## Limitations
Pipeline is original generic research code; it cannot read or modify a retail
game process. No runtime integration, title lifecycle, actual in-game
navigation/physics/perception, console ABI, signature verification or hardware
test. SPSC is exactly one producer and one consumer; reset is stopped-world;
scheduler inspection is consumer-only or quiescent. Rejected frames are
removed; the caller must retry the expected tick. Synthetic agent counts are
engineering workloads, not a title player limit. Local or emulated memory
sizes and timings are not native Xenon evidence. Sanitizer runs only cover
tested workloads. No actual console packaging or proprietary SDK.

## Next
M2h.2 full static link CI is green. M3a provider contract and host/PPC/candidate CI
passed. M3b/M3c owner listings and archives reviewed; M3d provider v2 CI green; M3e provider v3 lifecycle CI green; M3f independent readback conformance CI green; M3g outer export evidence
and local tests passed; M3g core and candidate CI green. M3h records community
leads and the PC bot reference; all four core CI jobs passed. M3i original
route field all five CI jobs green. M3j original route-to-motion control
local tests passed; actual title motion, geometry and local admission remain
unknown. M2i host BXH1 runner, decoder and ELF audit regressions passed;
native candidate compile/static ELF audit now passed on M3l; M2j has correlated linked
member evidence and verified an original font replacement in both ELF
images; remaining notices/lifecycle/launcher for H0 next.
M3k local shared-goal management and M3l integrated policy-to-motion bridge
complete; GCC/Clang/PPC32/pinned compile passed, PPC64 initiation failure
corrected (ba2ff8e all six CI jobs passed). Actual provider/observations/input release
and independent readback still needed.
No console execution before the owner green light.
Prioritize verified console-specific offline
session interfaces, agent lifecycle, observations, command delivery and
independent effect readback; do not assume the PC build or report provides
these. Continue evidence review of a permission-compatible concrete provider.
Continue independent test preparation; no native execution or integration claimed. Continue the
documented-interface feasibility review concurrently where host-side evidence
allows it. Defer physical
execution only. State the actual hardware dependency and proposed minimal
test when host work can no longer resolve it; do not invent a permission gate.

M2k promotes the existing M3l integration regression into a shared, bounded,
freestanding motion probe (15 sessions, 3,840 ticks, identical digest
36e2a94ef6a407e2). BXH2 includes BXM1 in a 474-byte report; the strict
decoder accepts BXH1 only as historical version 1 evidence. Host regression,
report mutation tests and scheduler bench passed. Source 70c6a75: all six CI
jobs green; both PPC reports match, native compile/ELF/font/map audit passed.
All archive member selections and allocated contributions match M2j exactly.
The native build includes the real adapter, goal pool and motion bridge; no physical
run or actual game provider. See analysis/M2k-integrated-native-probe.md.
Continue native dependency review and seek documented actual provider
interfaces. H0/I0 remain open. No physical execution before owner's approval.

M3m: implemented original view-relative motion projection and once-only
explicit neutral control for valid live actors. New ViewSample binds fresh
heading/current assignment to session, epoch, tick and actor generation.
LocalControl is abstract planar forward/lateral, not an engine ABI.
Projection checks the actual published record, and claim recomputes using
a refreshed view/assignment; both claim APIs share the same ledger.
2,304 exact projection cases, identity/refresh/fault tests and 169,672 neutral
claims in the same integrated workload (5,450 movement claims; unchanged
36e2a94ef6a407e2). Local test/test-json/bench and freestanding adapter
object audit passed. Source 65f98c8: all six CI jobs passed, both big-endian
Linux workloads exactly matched local counts. Native ELF/font/map audit
passed, archive selections and retained bytes identical to M2k. Native runner now exercises both movement and neutral
projection; BXH2 wire schema unchanged, so exact candidate identity matters.
See analysis/M3m-local-control.md. Continue H0 + I0; still no actual
Frostbite observation/input mapping, engagement controller or game readback.
Do not execute on hardware before owner approval.

M3n adds independent engagement projection to MotionBridge's existing
one-shot control path. EngagementSample carries an externally selected
actor key, visibility/eligibility, normalized relative error and readiness.
Both movement and engagement use the same ledger; only fresh authorized
engage policy can produce look/activation, and controlled targets must
match the current roster generation. No actual target selection or game
input is exposed. Local focused 450 exact look projections, freshness,
malformed/identity/retirement/expiration checks. Shared integrated workload:
26,311 engagement ticks, 6,031 look, 2,951 activation, 17,329 holds;
160,690 neutral controls, original motion digest unchanged. Independent
Python scheduling/perception oracle derives engagement digest
ded951903295beed. BXH3 (15 lines/556 bytes LF; require version 3) retains
BXM1 plus new BXC1 report; strict legacy parsing and 942 malformed capture
cases. Local test/test-json/bench and adapter audit passed. Source b1b16f1:
all six CI jobs green, both PPC Linux reports exact, native ELF/font/map
audit passed with archive selections and retained bytes unchanged from M3m.
See analysis/M3n-engagement-control.md.
No native execution or actual game provider; H0/I0 remain open.

M3o: complete bounded candidate frames and deterministic original target
selection (known aim, range cost, max absolute error, stable slot tie).
Validate all keys/duplicates, relevant errors and current observer epoch,
tick/generation; ignore hidden/ineligible/replaced controlled targets.
Perceived projection and reselect-at-claim use the same existing ledger;
no cached target, no direct engage sample override. 5,040 permutations and
max-size/invalid/retirement/readiness cases; integrated suite actually claims
all 26,311 engagement ticks through selection (14,935 selected opportunities,
4,964 better-cost alternatives). Direct projection baseline digest unchanged,
selected claim digest 3b7a26495476eafc independently derived in Python.
New BXH4/BXC2 uses same 15 lines/556 LF bytes as BXH3, requires version 4;
legacy v1/v2/v3 remain explicit historical evidence. See
analysis/M3o-target-selection.md. Full local suite and adapter audit passed;
source 0e62486 all six CI jobs green, both PPC reports exact, native static
audit passed; selected/retained archive members unchanged from M3n.
Native CI still compile/static-only; no
physical execution or actual game enumeration, geometry, authority,
input mapping or readback. H0/I0 remain open.

M2l: actual native LOAD-input SHA-256 inventory with strict static receipt
correlation; all original objects, SDK/compiler CRTs and runtime archives
identified, including selected/read-but-unretained inputs. 18 reviewed
pinned public SDK source/build/notice blobs verified by Git blob and raw
SHA-256. 27 malformed identity/evidence cases rejected locally. Source
review confirms normal XeLL-specific entry and runtime exit, including
hardware/driver shutdown, possible reload/reboot or busy-thread loop;
automatic video mode selection can access platform configuration. The
original program requests no persistent writes; upstream interactions are
not validated on the console. See analysis/M2l-native-provenance.md.
Text provenance only, no deployable candidate, no native execution.
First M2l build eb7dfec all six jobs green; native log confirms 27 LOAD
inputs, 18 source identities and 401,920 load bytes. The six immutable
compiler runtime input hashes and M2f OCI config ID now form an exact baseline.
Remaining H0: transitive runtime source/notice provenance and existing
launcher compatibility; verify native lifecycle in H1 only with owner
approval. I0 actual title provider/local authority still unverified.
