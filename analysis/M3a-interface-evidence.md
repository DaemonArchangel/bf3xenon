# M3a — offline interface evidence and original provider adapter

## Evidence, not assumptions

M2h final static-link candidate and four host/PPC Linux jobs passed; the
documentation-only follow-up [52023724983](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52023724983)
also passed. Our original workload links for the Xenon candidate but is not
a runnable console package or a title-integrated bot.

Public reference review (2026-12-26):
- [EA Xbox 360 BF3 manual](https://eaassets-a.akamaihd.net/eahelp/manuals/battlefield-3-manuals_Microsoft%20XBOX360.pdf),
  multiplayer and co-op sections: documents online match selection, social
  and progression features. It does not document an offline local server or
  an extension interface for developers. Absence in this player manual does
  not prove that underlying internal features are absent.
- [EA online services shutdown list](https://www.ea.com/legal/service-updates/a-h):
  BF3 on Xbox 360 and PS3 is listed under November 7, 2024. The official
  online service is not a viable dependency for this offline project.
- [Venice Unleashed mod structure](https://docs.veniceunleashed.net/modding/structure/)
  documents separate client/server/shared extensions; the [server setup page](https://docs.veniceunleashed.net/hosting/setup-win/)
  documents a Windows-hosted VU server. Useful architectural comparison only:
  neither establishes an Xbox 360 extension interface or compatibility with
  the unmodified console client. No VU code or game code was copied.
- Our own [M0 metadata inventory](M0-xex-feasibility.md) establishes four
  exact stored-payload pairs across campaign and multiplayer, not a decoded
  call graph, local server or navigation interface.

| Requirement | Current Xbox 360 evidence | Gate |
|---|---|---|
| Local match initialization | No documented provider identified | Unverified |
| Offline simulation authority | No documented provider identified | Unverified |
| Stable agent IDs and creation/cleanup | No documented provider identified | Unverified |
| Observation source and navigation | Campaign exists; reuse not verified | Unverified |
| Command acceptance and action dispatch | No documented provider identified | Unverified |
| Native runtime/ABI | Xenon candidate static link, not execution | Unverified |

A component loader would not create match authority by itself. A server tool
for a different platform is not a verified Xbox 360 solution. A speculative
replacement of the proprietary server or a title-specific recreation is not
part of this design. The next evidence item is a read-only listing of file
paths and sizes from the two owner-held discs (requested, not needed for mock
validation). Look for additional modules/documentation without extracting
or publishing game payloads. A filename alone does not prove function.

## Independently authored provider boundary

The MatchProvider C++ contract is original and deliberately abstract, not a
Frostbite protocol, DLL interface, hook table, replacement server or title ABI.
It requires five explicit capabilities: offline authority, match lifecycle,
agent lifecycle, observations and command delivery. All four callbacks must
exist and the contract version must match. Capability values are declarations,
not verified authorization or proof of real authority. Only the synthetic
provider is implemented.

- start validates request, capabilities, callbacks and the provider's bounded
  nonzero session ID and distinct nonzero agent IDs; a successful but malformed
  begin requires cleanup and prevents observation or delivery.
- advance validates the provider's session/tick/count/ID order and health data,
  then submits one snapshot to the existing FramePipeline. It emits only
  the budgeted intent decisions, in round-robin scheduler order, addressed to
  stable IDs. A provider must fully fill observations for the current roster.
- stop is explicit; a failed cleanup stays faulted. Observation/pipeline or
  delivery failure halts subsequent advances; no automatic retry of delivery
  (it may have partly succeeded externally). Scheduler state can be one
  step ahead of delivered ticks after an uncertain delivery, deliberately
  preserved for diagnostics; cleanup and new session required.
- Provider owns actual agent creation, platform action execution and cleanup.
  Stable IDs represent agents for the session, not avatars or arbitrary
  title-memory addresses. Dynamic roster changes, death/respawn semantics,
  pathfinding and any concrete title mapping remain outside this increment.
- Single-owner synchronous calls; no reentry, dynamic allocation, retained
  references or actual platform calls. Provider context must outlive the
  session. No game network traffic, game-memory operations or title binaries.

Local hosted test: 28 independent mock sessions, 7,168 delivered ticks,
101,376 commands verified against a serial scheduler; six populations and
variable decision budgets. Capability/version/callback/argument failures,
malformed rosters, stale session/tick, wrong count/ID, missing or malformed
health, observation/delivery failure, failed cleanup, explicit retry and
restart are checked. All local core/JSONL/scheduler tests passed. GCC host
adapter object 10,576 bytes in memory (not target size or timing); combined
relocatable audit passes with only a known ordinary byte-memory helper.
Host and Linux PPC CI run the mock tests. Pinned Xenon candidate compiles
and partially links the adapter object with the existing workload, independently
audits exports, dependencies and stack frames; it does not run the adapter or
contain an actual provider. [Core CI 52029348954](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52029348954)
all four jobs passed, PPC32/PPC64 each reproduced 28 sessions and the exact
101,376 commands. Adapter size 10,544/10,576 bytes respectively in Linux
PPC ABI. [Pinned Xenon CI 52029349027](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52029349027)
passed; GCC 16.2.0 combined adapter/workload object has 8,248 executable,
24 read-only and zero writable static bytes, largest individual stack frame
1,632 bytes (adapter advance), and only the known memcpy/memset helpers.
These are compiler/static or Linux proxy results, not native execution.

## Reproduce

```sh
make -j2 test
make test-json
make bench
make adapter-object
python3 tests/audit_workload_object.py build/adapter-core.o x86_64 build/workload --adapter
```

M3 next: assess the metadata-only listing when supplied, determine whether a
permission-compatible provider exists and verify the real interface contracts
before implementing any title-specific adapter. If none can be established,
report that evidence limitation explicitly, rather than claiming that a
green synthetic provider or the presence of campaign AI resolves multiplayer.
No physical console test is requested at this checkpoint.

## M3b preparation — metadata-only disc inventory

`src/disc_inventory.py capture` walks an already-extracted local directory
and reads path/stat metadata only. It does not open the listed files, extract
ISO images, follow symlinks, include absolute paths or copy contents. It emits
JSONL of relative path and byte size. Capture requires access to each
owner-held directory; no title material is used in CI.

```sh
python3 src/disc_inventory.py capture "/path/to/extracted-campaign" > campaign-inventory.jsonl
python3 src/disc_inventory.py capture "/path/to/extracted-multiplayer" > multiplayer-inventory.jsonl
python3 src/disc_inventory.py compare campaign-inventory.jsonl multiplayer-inventory.jsonl
```

The two JSONL files may be provided privately by the owner. Comparison reports
counts of exact shared and unique paths, same/different sizes, case-fold
collisions, and candidate module/reference filenames; equal paths/sizes do
not imply equal bytes or prove functionality. The utility strictly rejects
malformed record shape, duplicate keys/paths, traversal/control characters,
non-integer/negative/oversized lengths and oversized input. Local synthetic
tests passed, including symlink refusal and Unicode path round trip.
Actual disc listings have not yet been received, so there are no new findings
on modules or offline provider feasibility. Do not commit private full
inventory or any game inputs in the public repository.

## M3b follow-up leads (public descriptions, not verified providers)

Two more relevant public leads surfaced during the broader search:
- [Xbox 360 community multiplayer project announcement, 15 November 2026](https://www.reddit.com/r/360hacks/comments/1xx3fhl/battlefield_3_online_update/)
  and [beta announcement, 22 November 2026](https://www.reddit.com/r/360hacks/comments/1y30my2/battlefield_3_online_beta/).
  The author reports a dedicated server and a console plugin. This is a
  self-reported online project, not independent validation of a working
  offline provider, public source, supported extension API or distribution
  permissions. Do not obtain, install or run an unverified plugin. A valuable
  next step would be asking the maintainers for documentation of their
  permitted extension interface, local-only authority, agent lifecycle,
  and whether they support adding independent bots without external service
  dependencies. No message has been sent and no compatibility is assumed.
- [Battl3Bots public project README](https://github.com/SanDiegoLAN/BF3_BotMod)
  describes bots for a dedicated BF3 server on PC, including LAN/offline use.
  The documented server executable and DLL are distinct from the Xbox 360
  client. This is an encouraging adjacent architecture reference, not a
  code or asset source or evidence of console compatibility. No software,
  proprietary server binary, navigation data or protected assets were fetched.

These leads change the order of investigation: prioritize documented,
permission-compatible cooperation with the console community project and
the owner disc listing in parallel. An online revival alone does not meet
our one-console offline goal, and no platform authentication bypass or
replacement proprietary service is proposed. The existing original adapter
is intentionally kept independent until the actual provider is established.

M3b utility/core [52029571095](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52029571095)
all four jobs passed, and pinned Xenon workload/adapter
[52029571105](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52029571105)
passed. Actual owner listings remain pending.
