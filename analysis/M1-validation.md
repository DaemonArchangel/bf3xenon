# M1 — independent AI and metadata hardening (2026-12-26)

## Results and scope

An original, fixed-capacity synthetic bot workload now supports up to 128
agents, with an allocation-free round-robin scheduler. The number 128 is an
engineering stress-test capacity, not a claim about any retail player limit.
The scheduler stores last intent, last refresh tick, and decision count per
agent. It consumes a caller-owned observation snapshot and clamps the work
budget to roster size. Invalid scheduled observations are rejected atomically;
zero work advances logical time without updating agents. Zero-health agents
return hold. No integration with a retail game process is implemented.

The deterministic scheduler bounds *decision count*, not elapsed time. For a
constant roster N and a positive budget B <= N, the maximum refresh interval
is ceil(N/B) scheduler ticks. An independent synthetic observation generator
uses explicit unsigned arithmetic; the replay digest hashes logical state fields
rather than raw struct bytes, to avoid padding/endianness dependence.

## Local verification

- 8,256 distinct population/budget combinations (all 1 <= B <= N <= 128)
  checked for round-robin fairness, exact work count, cursor wrapping, and
  refresh bound. Also checked invalid observations and inputs, unchanged state
  on rejection, reset limits, zero budget, empty roster and oversized budget.
- Replay fingerprint for seed 42, 32 agents, budget 7, 512 ticks:
  `ce6a390fd9c7d8af`. Golden asserted by regression tests.
- 2,340 deterministic single-bit and truncation mutations of a synthetic XEX
  header/payload, plus targeted malformed-field regression tests.
- JSONL integration tests: escaped paths, missing optional fields, invalid
  records, successful/mixed batches, exact multi-chunk payload grouping.
- Separate exact file-comparison test: mismatch after two full 64 KiB chunks,
  identical payloads at distinct offsets, changed file size rejected, and
  non-cryptographic shortlist fingerprint behavior.
- Re-inspected the original eight owner-supplied files locally with JSONL: eight
  successful records, zero failures, four unique stored-payload groups.
- All local tests passed under ASan/UBSan with leak detection disabled due to
  the traced host environment. No sanitizer findings in these tests. This is
  not a proof of parser completeness or memory safety on arbitrary inputs.

## Synthetic host benchmark

The [raw CSV](M1a-host-benchmark.csv) is one local x86-64 Linux host run, GCC
14.2.0, C++17, -O2. The workload excludes observation generation, console I/O,
rendering, pathfinding, physical simulation, and retail game logic. Each of 15
configurations has 500 untimed warmup ticks and 10,000 timed scheduler ticks.
3,360,000 timed decisions total. No real-time performance guarantee is asserted.

| Agents | Decisions/tick | Max refresh ticks | p50 (us) | p95 (us) | p99 (us) |
|---:|---:|---:|---:|---:|---:|
| 16 | 16 | 1 | 0.233 | 0.285 | 0.316 |
| 32 | 32 | 1 | 0.434 | 0.512 | 0.567 |
| 64 | 8 | 8 | 0.133 | 0.168 | 0.185 |
| 64 | 64 | 1 | 0.835 | 0.959 | 1.131 |
| 128 | 16 | 8 | 0.235 | 0.291 | 0.332 |
| 128 | 128 | 1 | 1.635 | 1.814 | 2.277 |

The largest sampled elapsed time across the run was 2.939932 ms. Host
scheduler/clock noise and test-environment effects are not isolated; there is
no absolute-time CI threshold. The fixed scheduler was 3,104 bytes and each
observation 8 bytes on this host; a full caller-owned observation array is
1,024 bytes. Neither size nor timing is asserted for Xenon.

## XEX memory and reporting changes

The CLI retains a path, size, payload offset and a non-cryptographic 64-bit
FNV-1a shortlist per unique stored payload instead of retaining every file.
For a matching shortlist key, the referenced file is reopened and compared
exactly in 64 KiB chunks. The hash is not the equality test and is not a
substitute for SHA-256 identity fingerprints. Current input still loads as a
whole (128 MiB cap), so this bounds retained payload memory across an input
batch rather than making the parser fully streaming. The batch assumes
references are unchanged files: missing/re-sized references fail comparison,
but same-size concurrent mutations are not fully detected. Keep local inputs
immutable during inspection. Additional inspection policy caps: 4,096 optional
headers, 1,024 PE-name bytes, 65,536 import-name-table bytes, 4,096 static library
descriptors.

`xex-inspect --jsonl FILE ...` emits file/error records and a final summary.
Numeric values are decimal (missing optional values are null). Library names
are arrays. Path byte encoding preserves ASCII as-is, escaping control
characters, quotes, backslashes and non-ASCII bytes as U+00xx where needed.
The normal human output remains available. Input errors produce nonzero exit
status. Group IDs are assigned by first occurrence within each run.

## Reproduction

```sh
make -j2 test
make test-json      # optional test requires Python 3
make bench
./build/xex-inspect --jsonl /path/to/local/inputs/*.xex
```

## Next gate: M2

Research an appropriate authorized native-console homebrew toolchain, create
original endian/ABI/atomic and workload probes, then measure them on suitable
hardware. Host performance is not a prediction of console FPS. Native-console
toolchain, architecture budget, offline multiplayer integration interfaces and
actual game execution remain unverified.
