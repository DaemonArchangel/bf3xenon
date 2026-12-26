# M2c — host-side recovery and lifecycle validation

## Scope and evidence
The owner requires exhausting feasible host-side development and validation
before a physical hardware test becomes unavoidable. The following tests exercise independently authored
synthetic observations and scheduler state only. No retail executable or title
interface is accessed; no console binary is created.

The prior M2b revision, including the Clang/libatomic CI fix, was verified
[green on all four Linux lanes](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52013135695).
The Clang lane also passed ASan/UBSan and TSan. M2c expands the existing
test-pipeline executable, so all four jobs and sanitizer builds run the new cases
without an additional CI lane.

## Mixed concurrent failure/recovery
The producer injects a deterministic sequence of malformed BXO1 snapshots,
wrong roster counts, future/stale ticks, and invalid budget envelopes into
each of the 13 existing golden workloads. The valid packet for each expected
tick is submitted unchanged on backpressure; no rejected packet advances the
consumer's scheduler. A producer-completion flag distinguishes transient queue
emptiness from missing publications. No reset occurs during concurrency.

| Check | Count |
|---|---:|
| Valid recovered frames | 25,088 |
| Synthetic decisions replayed | 537,018 |
| Invalid budget at ingress | 870 |
| Malformed queued snapshots | 1,936 |
| Wrong queued roster counts | 1,483 |
| Future ticks | 1,323 |
| Stale ticks | 1,090 |
| Total rejected inputs | 6,702 |

The consumer verifies exact rejection statuses, zero decisions and unchanged
logical state for each rejected queued frame, then matches the original
final-state, decision-total and full-sequence trace goldens after recovery.
The original clean threaded cases also remain in the suite.

## Stopped-world lifecycle
129 epochs cover every synthetic population size (0–128) and health threshold
(0–100). The queue ticket starts near uint32 rollover. Each epoch uses 32
valid frames and varied decision budgets; every state fingerprint matches a
serial scheduler. Attempts to reset with invalid count/configuration preserve
both scheduler state and pending work. A successful stopped-world reset
discards all explicitly queued pending frames.

- 4,128 valid lifecycle frames and 175,291 synthetic decisions.
- 1,806 rejected reset attempts; 387 pending frames explicitly discarded.
- No concurrent reset support is implied.

Local optimized Linux x86-64 tests and JSONL integration passed. The new
test's numeric counts and existing goldens are assertions, not merely output.
The existing elapsed-time output is for clean threaded cases only and is
informational. No native Xenon timing, in-game behavior, or console ABI
claim is made. The M2c CI run [52018633175](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52018633175)
passed all four Linux lanes including Clang ASan/UBSan/TSan.

## Reproduction

```sh
make -j2 test
make test-json
make bench
```

Next: expand bounded independent workload profiling and diagnostic contracts
on Linux hosts/emulators; prepare independent probes and investigate public
toolchains as feasible. Defer physical execution until it is genuinely needed.
