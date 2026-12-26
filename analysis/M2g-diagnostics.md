# M2g — bounded diagnostic trace

A transport-neutral original BXD1 record captures one consumer apply attempt.
It is independent of any retail process, console API, or game log protocol.
It contains no wall clock, addresses, native struct padding, or game assets.

| Offset | Width | Field |
|---:|---:|---|
| 0 | 4 | ASCII BXD1 |
| 4 | 1 | Version 1 |
| 5 | 1 | Explicit status code 0–5: empty, applied, malformed, wrong count, wrong tick, step rejected |
| 6 | 2 | Decisions, big-endian |
| 8 | 8 | Tick before, big-endian |
| 16 | 8 | Tick after, big-endian |
| 24 | 8 | Logical scheduler fingerprint, big-endian |

The codec rejects invalid status/version/magic, excessive decisions, wrong
record sizes, invalid tick transitions, and nonzero decisions on rejections.
It does not modify outputs on failure. The streaming, allocation-free FNV-1a
trace accumulator checks tick continuity and unchanged fingerprints after
non-applied records, and updates only after validation. This is a deterministic
regression fingerprint, not a cryptographic integrity or authentication format.
The first record may start at any tick; establishing a trusted initial state is
the external caller's responsibility. Records are consumer-owned or captured
after workers stop. No pipeline instrumentation in performance-critical code.

Local tests cover the canonical 32-byte vector and its independently computed
FNV-1a, all 2,048 single-byte mutations of the first eight bytes (1,912
rejected, 136 accepted), exact length/bounds, invalid state transitions,
no mutation on rejection, and canonical re-encoding. In 256 synthetic frames,
the clean trace has 256 records, fault trace 464 records (208 injected empty,
future tick, wrong count, malformed events). Every step compares scheduler
state with a separate serial reference. Final state matches while traces
differ; the sequence digests are frozen for cross-target CI.

| Trace | Canonical hash |
|---|---|
| Clean | cb5dc91ef6d21bfc |
| Fault | ccaf2c08936e3a18 |
| Final scheduler | d1cc8d49015d008a |

Run `make build/test-diagnostic && ./build/test-diagnostic` or full
`make -j2 test`. Core CI executes both host and PPC Linux hosted wrappers,
including ASan/UBSan; no target hardware or native title runtime required.
Diagnostic records alone do not encode full observation payloads and cannot
reconstruct an arbitrary external execution; the existing synthetic replay
generators remain the independent input source.
