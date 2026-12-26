# BF3Xenon handoff — 2026-12-26

## Current checkpoint: M2b (host-only integrated pipeline)
- Owner traveling, not ready for hardware tests. Keep all work host-side.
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
- M2b CI includes integrated pipeline test in all four lanes with fail-fast
  disabled and explicit job timeouts. Verify M2b implementation workflow
  before declaring cross-platform green.

## Reproduction
```sh
make -j2 test
make test-json
./build/test-pipeline
make bench
./build/xex-inspect --jsonl /path/to/local/inputs/*.xex
```
Use unchanged local game inputs; never commit them. Expected XEX inventory
is eight successes, zero failures and four unique stored payload groups.

## Read first
AGENTS.md; docs/ROADMAP.md; analysis/M0-xex-feasibility.md;
analysis/M1-validation.md; analysis/M2a-portability.md; analysis/M2b-pipeline.md;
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
Verify M2b cross CI, fix confirmed failures as needed. Continue original
host-side deterministic simulation and integration-contract validation. Native
homebrew toolchain and console work deferred until owner explicitly ready.
