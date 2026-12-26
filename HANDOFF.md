# BF3Xenon handoff — 2026-12-26

## Current checkpoint: M1 (local validation complete)

- Original project scope: offline bot feasibility on Xbox 360, not
  cross-platform recompilation.
- M0: eight owner-supplied XEX2 files inspected and fingerprinted; four exact
  stored-payload groups. Initial implementation CI passed Linux and macOS:
  [M0 workflow](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52001032929).
- M1: original fixed-capacity scheduler, per-agent state, deterministic
  synthetic observations, decision-count budget, refresh-bound and replay tests.
  Capacity 128 is a stress-test choice, not a BF3 player limit.
- M1: JSONL CLI, bounded retained payload memory, exact 64 KiB reference
  comparison, parser hardening and deterministic malformed-input tests.
- Local optimized builds/test suite and ASan/UBSan (LSan disabled) passed.
  Golden replay digest ce6a390fd9c7d8af. 8,256 scheduler population/budget
  combinations, 2,340 parser mutations, JSONL and file comparison tests passed.
  All eight supplied local files still yield four payload groups.
- 15 synthetic benchmark cases (3.36M timed decisions) measured locally:
  [raw timing CSV](analysis/M1a-host-benchmark.csv). No Xbox 360 measurements.
- CI runs tests and benchmarks on Linux/macOS. Verify the M1 workflow result
  against its implementation commit; configuration alone is not a green run.

## Reproduction

```sh
make -j2 test
make test-json    # Python 3
make bench
./build/xex-inspect --jsonl /path/to/local/inputs/*.xex
```

Use unchanged local inputs; never commit them. Expected JSONL summary for the
provided files is eight successes, zero failures and four payload groups.
The exact M0 fingerprints remain in analysis/xex_inventory.tsv.

## Read first
AGENTS.md; analysis/M0-xex-feasibility.md; analysis/M1-validation.md;
docs/ROADMAP.md; include/bf3xenon/bot_scheduler.hpp and xex.hpp.

## Limitations
No decrypted images, signature validation, proven runtime load order, access
to a game runtime, offline multiplayer integration interfaces, or console
execution. Bot policy only produces generic intents from synthetic observations.
It has no actual navigation/physics/perception or title ABI adapter.
The parser is metadata-only, not a complete format validator. Each current
file still loads whole (128 MiB cap); prior payloads are reread in chunks as
needed. Keep files immutable; same-size concurrent modification is not fully
detected. Timing benchmarks only measure the independent scheduler on a host,
not a full AI stack or console performance. License remains owner decision.

## Next work: M2
Investigate an independently authorized native-console homebrew toolchain.
Build original endian/alignment/ABI/timing probes and a console-friendly
synthetic-decision workload. Verify toolchain and runtime on real hardware
before making claims about Xenon performance or offline integration.
