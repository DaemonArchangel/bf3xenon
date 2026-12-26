# M2b — integrated host-side deterministic pipeline
Date: 2026-12-26

## Scope
The owner is traveling and unavailable for hardware tests. This milestone
combines three previously validated independent components (M1 scheduler,
M2a snapshot codec, M2a SPSC queue) into a single original host-side workload.
It does not introduce a game interface, title ABI, retail asset, navigation
implementation, or console executable.

## Architecture and contracts

The producer builds a canonical BXO1 observation snapshot and packages it into
a bounded in-process ObservationFrame (wire bytes, uint16 byte count and
uint16 decision budget). The producer can retry a frame unchanged when the
eight-slot SPSC queue reports full. The envelope is an independently defined
memory object, not itself a wire-format ABI; only the snapshot bytes have a
canonical serialized representation.

The consumer removes exactly one frame, validates the envelope and decodes the
packet. It checks the configured agent count and requires the packet's logical
tick to equal the scheduler's current tick. Only then does it apply the
decision budget. Valid zero-budget and zero-agent frames advance logical time
without decisions. Malformed/count/order failures do not mutate scheduler
state, but the bad frame is consumed; the producer must submit the expected
tick to recover. Full reports backpressure rather than overriding work. The
scheduler already clamps a valid budget to roster size. Pipeline input budgets
above 128 and impossible envelope sizes fail at ingress.

Reset is a stopped-world operation and discards pending frames after successful
scheduler reconfiguration. Failed reset preserves state and pending work. The
scheduler is owned by the consumer, so inspecting its state while it is being
updated from another thread is unsupported. Exactly one producer and one
consumer are permitted. The components and queue are allocation-free; the
host test harness uses std::thread for execution.

## Local validation

Optimized C++17 Linux/x86-64 build:
- All existing XEX metadata, JSONL, policy, scheduler and M2a portable tests
  passed.
- 13 pipeline scenarios (0 to 128 synthetic agents), including a 512-frame
  M1 golden scenario and twelve 2,048-frame variable-budget cases.
- 25,088 accepted observation frames; 537,018 applied synthetic decisions.
- Direct serial scheduler and threaded pipeline produce identical final-state,
  total-decision and full-sequence trace fingerprints in each scenario. Golden
  reference values are asserted on all platforms. The trace hashes each
  intermediate logical-state fingerprint, not a raw struct.
- Boundary tests: empty/full, oversize envelope, invalid health/budget/count,
  unsupported wire version, wrong count, duplicate/future tick, backpressure
  retry, zero budget/agents, failed reset preservation, valid reset discard,
  and uint32 ticket rollover. Rejected frames leave scheduler state unchanged.
- M1 reference digest remains ce6a390fd9c7d8af; pipeline full trace for that case
  is 75e839b64e00a0ae.
- ASan/UBSan passed for the new pipeline and prior probes (LSan disabled due
  to host constraints). Separate ThreadSanitizer run passed for the integrated
  threaded pipeline without a reported race. Sanitizer results are scoped to
  tested cases and do not establish formal correctness.

[Raw host result](M2b-host-results.txt) contains the 13 goldens, actual result
counts and one informational local threaded elapsed-time measurement.
In the tested x86-64 ABI, an ObservationFrame is 532 bytes and a complete
FramePipeline is 7,368 bytes, including queue and persistent scheduler state.
These sizes exclude temporary stack objects and OS thread stacks. The maximum
wire packet remains 528 bytes. No native Xenon size or performance is claimed.
Elapsed time includes synthetic observation generation, encoding, queue
transfer, decoding, scheduling, trace hashing and thread lifecycle; it is
not a scheduler-only benchmark, console FPS estimate, or CI pass threshold.

## CI handling
M2a implementation [52007311945](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52007311945)
passed all four jobs, including macOS. The subsequent documentation-only
[52007502603](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52007502603)
had three successful jobs and a cancelled macOS job with unavailable logs.
No code regression was established and cancellation cause was not available.
For M2b, both matrices now have fail-fast disabled and explicit job limits;
a failure on one host matrix lane will not interrupt the other due to matrix
fail-fast. This does not guarantee prevention of unrelated runner cancellations.
M2b runs the pipeline in both generic big-endian Linux PPC32/PPC64 QEMU jobs
and both native host jobs. See current implementation workflow for results.
No copyrighted title inputs, actual Xbox 360 packaging or console tests in CI.

## Commands
```sh
make -j2 test
make test-json
./build/test-pipeline
make bench
# Public Linux cross toolchains installed:
make -j2 BUILD=build/ppc32 CXX=powerpc-linux-gnu-g++ LDFLAGS=-static portable-probes
qemu-ppc build/ppc32/test-pipeline
make -j2 BUILD=build/ppc64 CXX=powerpc64-linux-gnu-g++ LDFLAGS=-static portable-probes
qemu-ppc64 build/ppc64/test-pipeline
```

## Next gate
Continue host-only original simulation and integration-contract testing,
including lifecycle, deterministic bounded workload scenarios, and portable
diagnostics. Actual BF3 runtime authority/interfaces, navigation, game
observations and actuation, console ABI and physical hardware are unverified.
