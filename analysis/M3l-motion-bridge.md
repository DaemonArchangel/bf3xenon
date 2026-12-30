# M3l — time-sliced intent to fresh movement (host validated)

## Gap addressed

The existing MatchAdapter produces only the policy decisions scheduled for
the current tick. RouteFollower requires an observation on every motion tick:
reusing the last movement vector, or passing only sparse policy updates to the
follower, would violate its temporal contract. M3l connects these original
components, without introducing a retail-engine interface.

- MotionBridge accepts the existing session-bound CommandBatch and a complete
  separate NavigationFrame in roster order. It validates session, exact tick,
  roster identities, generation transitions, bounded localization and every
  addressed command before changing any actor state. Empty command batches
  are valid and still require the next complete navigation frame.
- A configurable policy validity interval (1..128 ticks, including its
  issuance tick) allows slower decision updates; movement is regenerated from
  a fresh position, localization and current destination every tick. A missing
  or changed destination, revoked plan, lost localization, expired policy,
  unavailable actor or invalid frame suppresses movement. Replacements must
  receive their own decision; stale generations cannot reappear.
- Only move_to_cover, resupply and advance_objective with explicit original
  destination tickets request movement. Hold, engage, disengage and absent
  destinations do not invent a direction. A terminal follower remains latched
  on the same intent/ticket, even after another scheduled decision. A different
  explicit intent/ticket can start a new route. Loss of localization or a
  policy expiry must receive a fresh policy update before restarting.
- A one-shot local claim checks the exact latest record, session, bridge epoch,
  live tick, actor ID/generation and independently supplied current assignment
  ticket, and rechecks the plan reservation at the point of application.
  Repeated, altered, stale, foreign or superseded motion cannot be claimed.
  This is an authorization for the original code's output only, **not** proof
  of external delivery or action. Claims must be serialized with application;
  no automatic retry after a claimed movement. A real provider must ensure
  old movement is not latched in the engine if no fresh motion is supplied,
  and independently verify actual effects/cleanup. No engine input conversion
  or persistent-input cancellation API is implemented.
- Pointer identities in GoalTicket and bridge epochs are process-local, not
  network/wire or title handles. Keep GoalPool alive for all bindings. No
  change to MatchProvider v3, wire snapshot or existing BXP/BXH reports.

## Results

Reproduction:

```sh
make -j2 test
make test-json
make bench
make adapter-object
python3 tests/audit_workload_object.py build/adapter-core.o x86_64 build/workload --adapter
make BUILD=build/m3l-san CXXFLAGS="-O1 -g -std=c++17 -Wall -Wextra -Wpedantic -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all" build/m3l-san/test-motion-bridge
ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1 ./build/m3l-san/test-motion-bridge
```

Local x86-64 GCC core/JSONL/bench, freestanding adapter audit and focused
ASan/UBSan pass. LeakSanitizer disabled locally for the known execution
environment restriction; CI sanitizer configuration unchanged.

The integrated workload uses the actual MatchAdapter, GoalPool and
MotionBridge through original synthetic callbacks. Five population sizes
(1..128), three budgets each, 15 sessions of 256 ticks each, reverse-order
observations, sparse policy updates, explicit point-plant localization and
actor generation replacement. Its geometry is only a five-point abstract
graph; the plant moves directly to each requested adjacent node. It does not
model physical collision, combat, title timing, objective rules or networking.

| Metric | Count |
| --- | ---: |
| Integrated ticks | 3,840 |
| Accepted policy commands | 74,403 |
| One-shot claimed movement updates | 5,450 |
| Movement updates without a new policy decision on that tick | 698 |
| Duplicate movement claims rejected | 5,450 |
| Arrival holds | 73,324 |
| Unavailable slot samples | 3,822 |

The full canonical digest is `36e2a94ef6a407e2`, excluding pointer values and
layout. Focused tests separately cover delayed plan readiness, equal numeric
revisions in distinct slots, different current assignment at application,
malformed or replayed ticks, command duplication, missing localization,
retirement/reuse, session restart, policy expiry, stalling and terminal
latching; 16 malformed input/lifecycle cases revoke the entire batch.
No synthetic bulk plant stalls expected; the separate stationary fixture
exercises stall behavior.

MotionBridge object: 28,480 bytes on local x86-64, fixed 128-slot capacity
and no dynamic allocation in production code. Caller-owned NavigationFrame,
GoalPool and MatchAdapter are separate memory costs; native timings and
memory are not measured. The combined original adapter static audit has no
writable static state, one known runtime helper; bridge advance/update
individual host compiler frames were 208 bytes each (not nested bounds).
The new tests are in existing GCC/Clang/PPC32/PPC64 CI and the bridge in the
pinned Xenon workload compile audit. M3k and earlier native candidate runs
were still queued when checked; no failure logs or latest native build
evidence available.

## H0 companion change

The native candidate workflow now preserves the already generated linker
map as a bounded text artifact alongside the ELF/receipt audit. It checks
regular-file type, a 16 MiB maximum, and hashes the copied map; this allows
actual selected archive members and runtime inputs to be reviewed after a
successful build. No candidate binary is published. This does not complete
the dependency/notices review or establish any native execution evidence.

## Remaining gate

The original policy-to-motion path is connected and tested under varying
decision budgets. Actual offline admission, local authority, creation of
controllable actors, trustworthy localization, movement/aim/contact
semantics, persistent-input release and independent external readback are
not verified. A concrete permission-compatible console provider is still
needed. Neither this host pipeline nor standalone native homebrew proves
that a retail match can be initialized offline. No additional game files,
Xenia, deployment or physical tests requested.
