# M3k — shared destination scheduling (host validated)

## What changed

The independent planar route control from M3j previously served just one
destination per plan. An allocation-free, single-owner `GoalPool` now retains
up to four distinct destinations on a coherent abstract graph snapshot.
A request for an existing destination shares its ticket and field, whether
planning or ready. New destinations are explicitly admitted; capacity
exhaustion returns full rather than evicting another group's route. A single
settlement budget (1..128) is distributed round-robin across unfinished fields,
with a persistent cursor and exact actual-work/completion counters. Completed
fields incur no further settlement work. Each settlement retains the existing
bounded node scan and incoming-edge traversal.

A ticket identifies the pool, slot and plan revision. It is process-local, not
wire data or an engine handle. Only a matching current and ready reservation
exposes a plan. Explicit retirement revokes that slot globally, invalidates
existing follower bindings, and lets another destination occupy it with a fresh
revision. Every reconfiguration, including a malformed graph, revokes all
prior reservations. A retained foreign/stale ticket must resolve to nothing.
An owner must retain the ticket alongside buffered movement intents and compare
it with the actor's current assignment before application; distinct slots can
share a numeric plan revision. Actor generation and tick readback checks from
M3j and the provider remain required. This change does not implement an
actual engine provider or connect two different observation/control schemas.

## Measured results

```sh
make -j2 test
make test-json
make bench
make adapter-object
python3 tests/audit_workload_object.py build/adapter-core.o x86_64 build/workload --adapter
make BUILD=build/m3k-san CXXFLAGS="-O1 -g -std=c++17 -Wall -Wextra -Wpedantic -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all" build/m3k-san/test-goal-pool
ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1 ./build/m3k-san/test-goal-pool
```

All passed locally (GCC x86-64); LeakSanitizer was disabled for the focused
sanitizer run because this execution environment reports a ptrace-related
fatal error from LSan. The normal CI Clang sanitizer settings are unchanged.
The new golden checks 26 synthetic graph scenarios, including empty graphs
and a 128-node/512-edge full graph with maximum edge costs.

- 2,288 aggregate step calls; 14,554 actual settlements; 736 fields completed.
- 150,190 ready route queries matched an independent Floyd–Warshall oracle,
  including canonical successors, distances, and unreachable results.
- 445 duplicate requests shared existing tickets in the randomized workload.
- Golden digest `92f0a29203d180ff` (independent of pointer values and host endian).
- Focused cases cover capacity, stale/foreign/out-of-range ticket rejection,
  exact work fairness, failed reconfiguration, retirement during planning and
  after completion, slot reuse, equal numeric revisions across distinct
  plans, and continued motion by an unaffected actor.
- Pool object: 21,200 bytes on the local x86-64 ABI. Each slot deliberately
  reuses the full existing WaypointPlan, duplicating the graph/positions
  four times. This favors proven invalidation/route logic over a new shared
  graph ownership scheme. Four destinations is an engineering capacity, not
  a game mode or title constraint. Actual native memory/timing is unmeasured.
- Combined adapter static audit passes, including the new exports and stack
  reports; no writable static state and one known runtime helper remain.

The portable test is included in the GCC, Clang and PPC32/PPC64 Linux CI
matrix. The original pinned Xenon workload compile includes the goal-pool
object and its static audit; the separate standalone native probe report is
unchanged. At checkpoint, M3j and M2i GitHub jobs were still queued, with
no observed failure and no confirmed queue cause. Do not infer native
compile success from local tests.

## Remaining gates

Independent navigation computation now supports multiple concurrently
requested destinations. Actual local match initialization, authoritative
actor lifecycle, geometry, localization, motion mapping and corresponding
independent effect readback still require a permission-compatible concrete
provider. None is verified for the retail title. No game data was used.
Next prioritize real interface evidence and the first native candidate
build/audit/H0 review as soon as CI runs. No Xenia or console execution;
physical tests remain deferred until owner approval.
