# M3i — independent bounded route planning (2026-12-27)

## Motivation and scope

The community report in M3h suggests that artificial player movement has
been demonstrated on the target, but route following was unresolved.
This checkpoint develops independently authored generic navigation, without
assuming the console supplies a graph, coordinates or a movement interface.
No other project's source or navigation data was used.

## Implementation

`xenon::nav::RouteField` in `include/bf3xenon/route_field.hpp` is a fixed-capacity
reverse shortest-path field for a single goal shared across many starting
nodes. The caller supplies abstract directed edges with strictly positive
16-bit integer costs. Each graph has at most 128 nodes and 512 distinct
non-self edges. Nodes are dense abstract IDs, not game object IDs. It
copies the graph as incoming-edge lists; the caller can discard its input.

- Configuration rejects invalid bounds, null nonempty lists, duplicates,
  self edges and zero costs. Invalid configuration or a new goal invalidates
  old field results; partially planned fields never yield commands.
- Reverse Dijkstra finalizes a caller-bounded number of nodes per step
  (1–128); ties settle the lowest node ID, and equal-cost successor ties
  choose the lowest successor ID. Costs fit 32 bits: even a maximum-length
  simple path costs at most 127 × 65,535 = 8,322,945.
- Finite routes have a strictly decreasing distance at each next hop.
  A completed field serves arbitrary start queries in constant time, with
  explicit arrived, move, unreachable and invalid statuses. No query
  starts a per-agent search. An edge removal requires reconfiguration
  and a new field; callers must not reuse old results.
- No heap allocation, recursion, callbacks, static mutable state or
  floating point in production. Each settlement scans at most N nodes;
  across a complete field each edge is inspected at most once. Setup
  duplicate checking is O(E²) worst case and is not a per-tick operation.
  No absolute timing assumption on the console.
- The existing provider-v3 API, diagnostic format and scheduler goldens
  are unchanged. The independent partial-linked adapter object now includes
  the route field, with symbol, stack and dependency audit coverage.

## Verification

At the host ABI: `sizeof(RouteField) = 4,236` bytes; production route
field functions report static GCC frames of 8–24 bytes. These are **host**
measurements, not Xenon measurements or total nested stack requirements.

`tests/test_route_field.cpp` uses an independent all-pairs Floyd–Warshall
distance oracle and direct edge-cost checks. The fixtures include singleton
and disconnected graphs, cycles, ties, capacity limits, a maximum-cost
chain, 80 deterministic generated graphs, alternate edge order, copied input
lifetime, four planning budgets, and fail-closed invalidation/replanning.
For each reachable start, the test traverses the chosen next hops and
checks exact cost decrease, no loop and correct terminal node.

| Metric | Host result |
| --- | ---: |
| Completed fields | 6,108 |
| Oracle-matched start/goal cases | 142,788 |
| Finalized nodes | 130,796 |
| Individually verified path hops | 387,316 |
| Canonical result digest | `de7167f8fd733355` |

Local `make -j2 test`, `make test-json`, `make bench`, `make adapter-object`
and `python3 tests/audit_workload_object.py build/adapter-core.o x86_64 build/workload --adapter`
passed. CI adds the test to Linux GCC, Clang/ASan/UBSan and PPC32/PPC64
execution, and includes the isolated route field in the pinned Xenon
candidate static compile/partial-link audit. Existing tests remain intact.
No public test uses title data. The canonical digest and counts are asserted
on every test invocation.

## Limitations and next priorities

This is not a navmesh, route survey, collision system or Frostbite integration.
It does not define how to discover valid graph edges, localize actors,
move a character or measure position/heading in the game. The graph capacity
is an engineering choice for this prototype, not a claim about map size or
console player limits. One field covers one destination; multiple concurrent
destinations require additional fields or a future bounded scheduling policy.

Next, where useful independently, define a bounded navigation-to-control
contract with stale-graph/replan and progress handling; evaluate whether a
small shared-field cache is useful to avoid repeated search across goals.
Real console geometry, observations and input semantics remain dependent
on documented, permission-compatible interfaces. The offline session and
provider-evidence gates in M3h remain the highest integration priority.
Standalone native probe preparation remains separate. No console or Xenia
test requested.
