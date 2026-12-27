# M3f — provider conformance and independent acceptance readback

M3e [core CI](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52128836457)
and [pinned Xenon compile](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52128836336)
passed all five jobs.

## Scope

Provider v3 receipts describe a provider's claimed acceptance. They do not
prove that an agent received a command, much less that it changed the game
world. The new **optional** original ProviderConformance harness exercises
a supplied local provider plus a separately sourced, read-only witness.
It does not change the v3 interface or normal adapter path. It is not a
title ABI, protocol, plugin loader, or replacement multiplayer implementation.

- Require idle session readback before begin. Compare the active session
  and complete roster with independent readback, accepting unordered IDs,
  before allowing the first command.
- Invoke the real MatchAdapter for a caller-selected, bounded run of
  1–4,096 ticks. Only after a correct complete receipt, read the witness's
  events for that session/tick, including empty batches. Match the exact
  unordered (slot ID, actor generation, intent) set and count. Missing,
  duplicate, stale, wrong-ID, wrong-generation, wrong-intent and oversized
  readback fails the conformance run without retrying delivery.
- A receipt failure is still an adapter error; the witness cannot override
  it. Distinguish primary conformance/adapter status and cleanup status.
- On completion or fault, release an acquired session once and require an
  idle readback. Check even a false begin's claim of no acquired session.
  If cleanup fails, refuse a subsequent run until explicit retry_cleanup().
  If provider end succeeded but readback is unresolved, retry readback only,
  never end again. No repeated commands or automatic cleanup retries.
- Fixed-size caller-owned object, no allocation or external dependency.
  Readback matching is O(n^2) in bounded roster or batch size, deliberately
  separate from the normal decision path. Callbacks are synchronous and
  must complete and not reenter. Tick count is bounded, but callback wall
  time and a faulty native pointer are not sandboxed.

## Evidence requirement

Witness implementation must obtain event data through a genuinely separate
authoritative readback source, never copy requested commands or construct a
ledger from the provider receipt. A malicious or incorrectly implemented
provider/witness could still report fabricated evidence. The harness checks
contract coherence, not witness provenance, local authority, physical
execution, actual game movement or causal effects. Caller must separately
verify the provider/witness interfaces, permissions and semantics before using
them against any real runtime. The new test fixture is an original synthetic
world with actor-state updates and an independent observer reading its
actual event ledger, not a game implementation.

## Results

All local C++/Python tests and benchmark passed. M3f adds a separate test
executable (also run in host/PPC CI) and includes the harness in the pinned
compiler's combined original adapter object audit. Prior M3e suite remains
unchanged.

| Synthetic conformance metric | Result |
| --- | ---: |
| Sessions | 26 |
| Witness-checked ticks | 3,328 |
| Accepted events independently read back | 37,824 |
| Empty ticks checked | 832 |

The fixture varies population, budget, actor availability and event order,
and checks admission/version/capability gates, wrong/duplicate/oversized
session rosters, false/missing/altered/stale/duplicate/oversized event
readback, bad receipts, empty ticks, delivery failure, leaked begin,
false cleanup and witness-only cleanup retry. Test negative cases never
retry delivery. All existing replay goldens retained.

Host GCC x86-64 ProviderConformance instance: 15,112 bytes (includes its
own 12,368-byte MatchAdapter). Combined allocated relocatable sections:
9,953 executable, 124 read-only, zero writable static bytes. One unresolved
ordinary memory primitive (memset); largest individual compiler stack report
1,600 bytes in FramePipeline::try_apply, run() 128 bytes reported bounded.
These are host compilation measurements, not target timings, nested stack
bounds, or evidence of native runtime execution.

## Reproduce

```sh
make -j2 test
make test-json
make bench
make adapter-object
python3 tests/audit_workload_object.py build/adapter-core.o x86_64 build/workload --adapter
./build/test-provider-conformance
```

## Integration gate

A concrete permission-compatible local match provider and independent
authoritative event readback are still unidentified. The supplied outer
XEX/TOC evidence cannot establish them. If such an interface becomes
available, the first meaningful host-side integration test is a bounded
provider/witness run, beginning with one enrolled actor and independently
observed application acknowledgment, before broader workload testing.
The harness is ready for this without asserting a retail API or console
deployment. A physical console run of unrelated homebrew cannot resolve
the missing interface; do not request hardware merely to work around it.
