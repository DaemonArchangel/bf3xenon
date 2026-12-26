# BF3Xenon handoff — 2026-12-26

## Current checkpoint: M0
- Repository's original README: bots for BF3 on Xbox 360. Working scope: offline
  bot feasibility, not cross-platform recompilation.
- All eight local owner-supplied XEX2 files inspected, fingerprinted, and compared.
- Four distinct stored payloads; cross-disc pairs match byte-for-byte from each
  payload offset through EOF. Outer-header differences confined to execution
  and security information.
- C++17 read-only parser/CLI implemented; original generic bot policy added and
  tested against synthetic observations. No dependencies beyond compiler/Make.
- Synthetic malformed input and comparison regression suite passed locally;
  all eight local XEX files returned four payload groups with no parse errors.
- ASan/UBSan parser and actual-input tests passed with leak detection disabled,
  because LeakSanitizer cannot run under this host's tracing environment.
- Public CI passed on Ubuntu and macOS for implementation commit
  `e4329eef73f8fc16a0ffbdabe9b48330132aa7e4`. Both jobs passed compilation,
  synthetic tests, and the tracked-executable guard.
  [Verified run](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52001032929).

## Reproduction
```sh
make -j2 test
./build/xex-inspect /path/to/local/inputs/*.xex
```
Expected result from the supplied disc pair: eight metadata reports,
`Unique stored payload groups: 4`; per-file hashes/fields in
`analysis/xex_inventory.tsv`. Never commit inputs. Original executable data,
derived code, SDKs and keys are intentionally absent.

## Read first
AGENTS.md; analysis/M0-xex-feasibility.md; analysis/xex_inventory.tsv;
docs/ROADMAP.md; include/bf3xenon/xex.hpp and bot_policy.hpp.

## Key unresolved items
No plaintext image or real runtime behavior analyzed, no signature validation,
no proven load-order or import call graph, no asset analysis, no proven offline
multiplayer integration hooks, no Xbox 360 prototype executed. The bot policy
has no navigation, physics, perception implementation or title ABI adapter.
Current parser is a metadata subset, not a complete format validator; it
keeps one copy per unique file, capped at 128 MiB per input. License still open.

## Next work
M1: expand structured reporting and bounded-memory batches, strengthen synthetic
coverage, and add original bot-observation/intent simulation and update-budget
tests. Keep public CI green. Then pursue native-console original workload tests
using independently authorized toolchains (M2).
