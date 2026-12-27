# M3d — ordered identity reconciliation and explicit delivery receipts

## Motivation

The generic M3a adapter was validated against providers presenting a fixed
roster order and returning only true/false for command delivery. An actual
authorized provider might enumerate agents in a different order each tick;
a boolean alone cannot distinguish a complete acknowledged batch from a
queued or partially accepted batch. This checkpoint improves the original
interface and safety gates without inventing a title-specific provider.

## Contract revision 2

- MatchProvider version advances from 1 to 2. This is an intentional breaking
  change to the original research API, not an Xbox or Frostbite ABI. Reject
  version 1 rather than silently accepting callbacks with different semantics.
- On successful begin, a bounded insertion sort indexes nonzero, unique
  32-bit IDs without changing the authoritative roster/scheduler order.
  Each observation is validated using binary lookup against that index:
  unknown and duplicate IDs, malformed health and incorrect session/tick/count
  are rejected before scheduling. The resulting permutation is applied in
  place, so arrival order does not change intent decisions or delivery order.
  Sorted-index construction is O(n^2) once per session; per-tick lookup is
  O(n log n) and permutation is O(n), with fixed storage, no allocations.
- Reset observation fields including a nonzero-invalid tick sentinel before
  calling observe. A tick-zero observation with a missing tick is rejected.
- The deliver callback now fills a DeliveryReceipt giving the batch session,
  exact tick and accepted count. Both callback success and a matching complete
  receipt are required before advancing delivered_ticks. If the callback fails
  or the receipt is absent, wrong-session, wrong-tick, partial or excessive,
  fault the session. Provider acceptance may already have occurred; never
  automatically replay or resend the batch. Scheduler progress may be one tick
  ahead of the receipts. Stop/cleanup remains explicit and retryable.
- A receipt is a **provider assertion**, not independent evidence that external
  actors moved, fired or affected a simulation. A future actual provider must
  define its permission-compatible authoritative observation and acceptance
  semantics, and demonstrate effects independently. The API still requires
  a fixed stable roster for each session; dynamic agent addition/removal and
  respawn semantics remain unverified, not silently emulated.

## Verification

All local core and Python regression suites, scheduler benchmark and
freestanding GCC combined adapter object audit passed.

- Preserved 28 independent 256-tick mock sessions (7,168 ticks, 101,376
  commands compared to the serial reference), 14 sessions with changing
  observation permutations, and unsorted roster IDs including 1 and UINT32_MAX.
- Additional exhaustive 5-agent permutation test: 120 permutations,
  120 ticks, 360 commands, exact reference scheduler equality.
- Expanded negative coverage: unknown/repeated IDs, omitted tick and receipt
  at tick zero, incorrect/partial/excess receipt with possible external
  acceptance, false return after acceptance, explicit no-resend and cleanup.
- Host GCC x86-64 adapter object: 10,704 bytes of instance storage (128 bytes
  over M3a); allocated combined relocatable sections 7,635 executable,
  60 read-only, zero writable static bytes; only memset remains unresolved.
  GCC reported a 96-byte individual frame for MatchAdapter::advance; largest
  individual reported frame across the combined object is 1,600 bytes in
  FramePipeline::try_apply. Individual frame sizes are not a nested stack
  bound. These are host compiler measurements, **not** native Xenon timing,
  ABI, or resource guarantees.

M3c [core CI](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52068085328)
and [pinned Xenon compile](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52068085299)
all five jobs passed. M3d reuses the existing test target and candidate audit
so the revised contract is exercised in host/PPC CI and compiled by the
pinned candidate.

## Reproduce

```sh
make -j2 test
make test-json
make bench
make adapter-object
python3 tests/audit_workload_object.py build/adapter-core.o x86_64 build/workload --adapter
```

## Next gate

Public search on 2026-12-27 surfaced the previously recorded November
community-online beta and PC dedicated-server bot project again; neither
provided public documentation establishing a single-console offline provider.
The concrete question remains whether an authorized provider can create a
local authoritative match and enroll stable independent agents, expose
observations and confirm command acceptance/effects. Do not interpret the
improved mock adapter as evidence of such an interface. Continue host-side
investigation without fetching community binaries, leaked content or
reconstructing protected game code.
