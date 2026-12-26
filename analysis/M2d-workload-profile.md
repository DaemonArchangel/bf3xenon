# M2d — independent pipeline workload profiling

## Scope and results

Host-only measurement of the existing original synthetic observation pipeline.
No title data, game execution, console SDK or hardware access is required.

Seven fixed-seed populations/budgets, each with 2,048 logical frames, are run
in three modes: serial (one frame at a time), controlled eight-frame bursts,
and actual single-producer/single-consumer threads. For every profile the
harness verifies the accepted and applied frame counts, per-frame decisions,
exact encoded byte count, empty queue at completion and final fingerprint
against an independent direct scheduler run and fixed logical-state golden.
M2c's full-sequence and fault/lifecycle regressions remain separately enabled.
No wall-time or retry-count thresholds are imposed on concurrent runs.

Local optimized x86-64 results:

| Evidence | Value |
|---|---:|
| Profiles | 21 |
| Applied synthetic frames | 43,008 |
| Synthetic decisions | 1,376,256 |
| Published canonical wire bytes | 10,936,320 |
| Controlled burst full-queue events | 1,792 |
| Persistent FramePipeline object | 7,368 bytes |
| Scheduler object | 3,104 bytes |
| Queue object (including indices) | 4,264 bytes |
| Queue payload slots | 4,256 bytes |
| Max wire packet | 528 bytes |
| In-process frame envelope | 532 bytes |
| Decoded Snapshot object | 1,040 bytes |
| Three host harness timing arrays | 49,152 bytes |

These ABI-dependent object sizes exclude stack temporaries, thread stacks and
library/OS overhead. The timing arrays and counters are only in the separate
profiling harness; no changes or instrumentation were added to the pipeline
runtime structures.

## Measurement definitions

- Encode duration covers the wire encoder, not synthetic observation generation.
- Publish duration covers queue publication, including retries and yields in the
  threaded mode. Serial runs have no full events; each burst deliberately probes
  a full queue once before draining (that probe is separate from publish timing).
- Apply duration covers a successful consumer call, including decode, validation
  and scheduler step; empty polls are counted separately.
- Whole trial elapsed time includes fixture generation, queue and consumer work,
  harness accounting, clock overhead and, in threaded mode, worker lifecycle.
  Sorting and direct-reference checks are outside the measured interval.
- Retry and empty-poll counts are scheduling-sensitive, not a hardware queue
  occupancy measurement. The burst mode verifies the eight-slot capacity under
  controlled conditions.
- p50/p95/p99/max use nearest-rank statistics over 2,048 samples per stage.
  Timing is informational and not a Xenon prediction; clock overhead,
  preemption, virtualized host scheduling and workload differences matter.

[Raw local profile CSV](M2d-host-profile.csv) provides one illustrative x86-64
run. The CSV schema and exact workload counts, goldens and ordered timing
quantiles are validated independently by a Python 3 harness. Every CI job runs
untimed verification; the Linux Clang sanitizer jobs repeat verification.
GCC and Clang host CI also publish timing CSV and object-size text artifacts;
PowerPC emulated checks report object sizes and functional results, not
console timings.

## Reproduction

```sh
make -j2 test
make test-json
make bench
make pipeline-bench
./build/pipeline-bench > profile.csv 2> profile.txt
python3 tests/test_pipeline_profile.py profile.csv
```

Current local optimized, JSONL, scheduler benchmark and CSV checks passed.
Read CI for cross-target results. The prior documentation revision
[52019106321](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52019106321)
was verified green in all four Linux lanes.

## Next gate
Continue host-side work: portable structured diagnostic/replay contracts,
public toolchain feasibility and independent original architecture probes.
There is no native Xenon result yet, and no physical-hardware-only blocker
identified by this milestone.
