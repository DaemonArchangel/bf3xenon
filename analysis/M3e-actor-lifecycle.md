# M3e — actor lifecycle and generation-addressed delivery

M3d [core CI](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52126261451)
and [pinned Xenon compile](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52126261510)
completed successfully in all five jobs.

## Why this matters

The original adapter treated persistent roster IDs as if they always
identified command-addressable actors. A slot can be temporarily unavailable,
or the actor behind an ID can change. A delayed command for a retired
instance must not target its replacement. None of this assumes a specific
game's spawning mechanism. This revision models it at the generic boundary.

- Original provider API version 3, deliberately incompatible with v1/v2.
  Every observed ID carries an explicit generation: 0 unavailable,
  1 through UINT32_MAX-1 command-addressable, UINT32_MAX reserved for
  missing data. A provider must assign strictly increasing generations to
  newly created instances and must not reuse or wrap them within a session.
  If a slot is unavailable, ignore its observation payload; canonicalize to
  zero health for a scheduler hold. A command-addressable actor may report
  health zero; the original policy yields hold. Availability is supplied by
  the provider, not inferred from health.
- Validate every slot, including unscheduled slots, and carry generations
  through the existing in-place identity permutation. A monotonically
  increasing replacement may appear without an observed unavailable tick;
  after a slot becomes unavailable, its prior generation cannot return.
  Missing, regressing or reused generation faults before the scheduler changes.
- Preserve fixed roster, round-robin slot budget and serial scheduler
  goldens. Unavailable slots still consume their normal budgeted decision
  turns but are omitted from command batches. This conservatively bounds
  work; it is not an adaptive live-agent scheduler or a native spawning API.
- Each emitted command addresses (stable slot ID, actor generation). The
  provider must validate both against its current authoritative state at
  application time, rejecting retired instances rather than acting on a new
  actor. The adapter cannot independently guarantee that external behavior.
- Even empty command batches require a complete, matching receipt so there
  are no skipped ticks. Commit generation history only on acknowledgement.
  Uncertain delivery faults without retry, retaining the existing stop and
  cleanup rules. A new session resets the generation table.

## Local validation

All core and Python regressions, scheduler benchmark, and freestanding
combined object audit passed. Existing M3d 28 sessions/7,168 ticks/101,376
commands and 120 permutations/360 commands remain unchanged for always
available actors. Added 28 independent lifecycle sessions across the same
six population sizes and varied budgets:

| Metric | Result |
| --- | ---: |
| Acknowledged ticks | 7,168 |
| Generation-addressed commands independently checked | 69,234 |
| Unavailable scheduled slot decisions suppressed | 32,142 |
| Zero-command batches acknowledged | 1,782 |

The reference checks exact scheduled order, stable IDs, generations, intent,
scheduler fingerprints, command buffer clearing and equality between
scheduled slots and emitted plus suppressed counts. Includes staggered
unavailability/appearance, complete blackout, direct replacement,
unordered observations, stale/missing generations on unscheduled slots,
generation ceiling, restart, simulated application-time replacement rejection,
and missing empty-batch receipts. No external code, binaries or game assets.

Host GCC x86-64 adapter instance size: 12,368 bytes (+1,664 relative to
M3d). Combined relocatable allocated sections: 8,115 executable, 60 read-only,
zero writable static bytes. Only memset unresolved; individual reported
MatchAdapter::advance stack frame 96 bytes, largest function frame in
combined object 1,600 bytes. Host sizes are not console memory or timing
measurements; individual stack frames are not a nested call-chain bound.

## Reproduce

```sh
make -j2 test
make test-json
make bench
make adapter-object
python3 tests/audit_workload_object.py build/adapter-core.o x86_64 build/workload --adapter
```

## Next gate

The independent adapter can now represent stable slots and changing actor
instances but does not create, observe or control real title actors.
The unresolved interface evidence is still authoritative offline match
creation, enrollment, genuine state/availability observations and verified
action effects. A provider must be documented and permission-compatible.
Without this evidence the existence of a retail local provider is unknown;
a physical console test of an independent probe cannot settle the question
by itself. Continue useful host-side integration readiness and provider
evidence work, rather than claiming hardware is the only remaining blocker.
