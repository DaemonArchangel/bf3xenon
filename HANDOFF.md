# BF3Xenon handoff — 2026-12-26

## Current checkpoint: M2a (host-only architecture work)
- Project scope: offline bot feasibility on Xbox 360, not cross-platform
  recompilation. Keep original prototypes and metadata separate from retail
  inputs.
- Owner is traveling and not ready for hardware tests. Work must continue
  through host tests, cross-compilation and CI; do not request a console run.
- M0: eight original XEX2 files inspected/fingerprinted; four unique stored
  payloads. [M0 CI](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52001032929).
- M1: deterministic original bot scheduler, bounded retained XEX payload
  grouping, JSONL, synthetic benchmarks. Commit 2fd96437556bbfb0a36606c44c5976ac9ec803db
  [verified green](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52002664539).
- M2a: original canonical big-endian observation snapshot codec, fixed-capacity
  SPSC queue with acquire/release publication and wrapping 32-bit tickets,
  endianness/pointer-width probe, serialized replay matching M1 golden digest.
  Local optimized tests, existing JSONL checks and C++ ASan/UBSan tests passed
  (LSan disabled); 129 batch sizes, 100,000 threaded FIFO records.
- Both generic PPC32 and PPC64 Linux emulation jobs **passed**, as did Ubuntu
  host validation, on implementation commit 44ef7b63867db4d25ba8be733ffbf8ff5b737a58.
  [Verified M2a workflow](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52007311945);
  macOS still queued at this verification point. Both PPC jobs report exactly
  ce6a390fd9c7d8af, canonical byte format, 100,000 FIFO records, and 32-bit
  index atomics lock-free. Local portable ThreadSanitizer run also passed.
  Local host lacks PowerPC cross-compiler and QEMU; CI supplied those.

## Reproduction
```sh
make -j2 test
make test-json
make bench
./build/xex-inspect --jsonl /path/to/local/inputs/*.xex
```
For cross tools and commands see analysis/M2a-portability.md. All inputs remain
unchanged and out of Git. Expected XEX summary is eight successes, zero
failures and four payload groups. M0 fingerprints in analysis/xex_inventory.tsv;
M1 timing data in analysis/M1a-host-benchmark.csv.

## Read first
AGENTS.md; docs/ROADMAP.md; analysis/M0-xex-feasibility.md;
analysis/M1-validation.md; analysis/M2a-portability.md;
include/bf3xenon/snapshot.hpp and spsc_queue.hpp.

## Limitations
No decrypted game image, verified load order, signature validation, in-game
runtime interfaces, or actual Xbox 360 execution. The bot scheduler and wire
format are independent original research artifacts; no actual navigation,
physics, game perception or title ABI adapter. Snapshot records are not title
ABI structures. SPSC is exactly one producer and one consumer; threaded test
is not a data-race proof. The XEX parser is metadata-only; inputs must remain
unchanged during the run. Host and emulation timings are not Xenon timings.
No proprietary SDK, actual console toolchain, console executable packaging or
license decision in this batch.

## Next work
Monitor final macOS CI, expand deterministic synthetic workload and portable interfaces,
test boundary cases on host. Native homebrew runtime and console tests remain
deferred until owner returns and explicitly becomes ready.
