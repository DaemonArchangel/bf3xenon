# M3j — independent route-to-motion control (2026-12-30)

## Motivation and scope

M3i computes a shared cost field, but cannot use position feedback to
guide an agent or identify when movement has stopped. M3j adds a separate,
independently authored planar integer motion controller. It does not assume
Frostbite geometry, coordinate units, actor localization or input layout.
The M3h console report is still secondhand; fully offline admission and an
actual permission-compatible provider are unverified.

## Implementation

- `WaypointPlan` owns one copied graph and its dense, distinct, bounded
  planar waypoint coordinates. Every configuration/goal attempt increments
  a non-reused revision (even on failure); exhaustion permanently invalidates
  the object. Ready routes and positions are inaccessible for invalid or
  partially computed fields. One plan is shareable by many followers.
- `RouteFollower` binds one plan identity, plan revision, nonzero actor slot
  and generation, initial logical tick and bounded configuration. An
  observation must match those identities and the exact expected tick.
  Caller localization is the last reached node, not a nearest-node guess;
  node changes must match the previous target and be within the arrival
  radius of its position. Arrival requires spatial evidence, not just a
  node ID. No controller invents a localization transition.
- When moving, emit signed world-space direction axes, with the major axis
  at full scale (32,767) and the other proportional to the displacement.
  Use the L-infinity metric, not Euclidean speed normalization. Coordinates
  are limited to ±32,767 in abstract units; max signed product is
  65,534 × 32,767 = 2,147,352,578, within signed 32-bit range.
  No heap, float, recursion or mutable static state. This is not an engine
  input packet, acceleration model or collision avoidance implementation.
- Within arrival radius but without a node change, emit zero axes and
  await localization. Count samples without cumulative improvement by the
  configured progress threshold; insufficient movement or prolonged lack
  of localization latches a stall. No motion on unreachable targets, stale
  plans, bad actor/tick/localization data, terminal arrival or tick
  exhaustion. Each terminal state needs explicit restart/replan. A failed
  start also revokes prior movement state.
- A moving/awaiting result carries actor, tick and plan revision. The eventual
  provider must independently validate these stamps at application; controller
  status is not a receipt or proof that an external agent actually moved.
  Provider v3, intent policy, wire format and existing goldens are unchanged.

## Verification

`tests/test_route_follow.cpp` includes a simple, independent abstract point
plant with variable movement increments and delayed localization, plus fault
and reconfiguration tests. 48 seeded shared-plan scenarios span abstract
graphs and populations up to 128, deliberately isolated nodes, varied goal
positions and directed paths. Counts and canonical trace digest are asserted
across the hosted and big-endian Linux execution lanes.

| Metric | Host result |
| --- | ---: |
| Shared-plan sessions | 48 |
| Observations | 137,907 |
| Verified directional intents | 111,522 |
| Zero-axis localization holds | 24,801 |
| Confirmed node transitions | 11,786 |
| Arrivals | 1,386 |
| Correctly unreachable | 198 |
| Canonical digest | `6c2f27dda7bce57b` |

Fault coverage includes wrong actor/epoch, stale or skipped ticks, invalid
coordinates/localization, distinct plan with equal revision, invalid graph
and goal, caller input mutation, stalled/noisy movement, delayed localization,
goal proximity, maximum legal coordinate deltas, reserved tick and explicit
restart after topology/actor replacement. Revision exhaustion is guarded
in code, not empirically driven through 2^64 updates.

Host ABI footprint: 5,288 bytes per plan and 56 bytes per follower (about
12.2 KiB combined for one shared plan plus 128 follower states). GCC static
stack reports 80 bytes for advance, not a nested stack bound. These
measurements exclude provider, graph discovery and real simulation, and
are not Xenon memory or timing evidence.

Local `make -j2 test`, `make test-json`, `make bench`, `make adapter-object`
and `python3 tests/audit_workload_object.py build/adapter-core.o x86_64 build/workload --adapter`
all pass. The test is included in GCC/Clang sanitizer and PPC32/PPC64 lanes;
the independent controller is included in the pinned Xenon candidate
partial-link and stack/dependency audit. M3i core and candidate CI verified
all five jobs green before this iteration.

## Remaining gates

This is deliberately a planar point-plant prototype: it does not provide
world-state sampling, traversal validation, collision avoidance, vehicle
handling or live game input. Direct movement between waypoints assumes
the provider has supplied traversable segments and coherent localization.
Neither the controller nor the route planner is wired into a real match.
A documented, permission-compatible provider and offline session admission
remain the integration priority; the user can later choose how much
feature depth makes sense after single-agent runtime conformance. Next
host-side candidates are shared destination scheduling and preparation of
the standalone native probe (H0). No physical execution or Xenia requested.
