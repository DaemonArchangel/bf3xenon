# M2h.1 — integrated original workload probe and Xenon compiler gate

M2g [52022001580](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52022001580)
passed all four host/PPC Linux jobs. M2f's pinned Free60 compiler experiment
compiled and linked a small architecture probe; this checkpoint advances from
primitive instructions to **the entire original decision/pipeline workload**
(policy, scheduler, synthetic observations, snapshot codec, SPSC queue,
pipeline, diagnostic trace and callable probe).

## Integrated BXP1 probe
The caller constructs and exclusively owns a C++ WorkloadWorkspace and supplies
a distinct writable output buffer. No allocation, clock, OS API, game memory,
native startup or retail API is part of this original probe. Workspace sizing
is compiler ABI-specific. The integrated probe reproduces the M2g clean and
fault replays, explicitly starting with a queue ticket near 32-bit rollover.
It checks 256 applied frames, 1,792 decisions and 208 injected rejections in
the fault replay (464 records), fixed logical trace hashes and final state.
The clean replay has 256 records. It writes its report only on success.

| Offset | Field | Bytes |
|---:|---|---:|
| 0 | BXP1, version 1, three zero reserved bytes | 8 |
| 8 | pipeline, scheduler, workspace, frame sizes | 4 each |
| 24 | applied frames, decisions, injected events, fault records | 4 each |
| 40 | clean trace, fault trace, final scheduler fingerprints | 8 each |

All multi-byte fields are canonical big-endian. Local hosted tests verify both
replays twice, 66 invalid arguments, repeated workspace use, byte-unaligned
output and guard bytes. The stable fingerprints are M2g's frozen values.
Local optimized tests, JSONL and scheduler benchmark passed. Local x86-64
GCC measured pipeline 7,368, scheduler 3,104, workspace 8,392 and frame 532
bytes. The combined partial-linked object has no named unresolved dependencies
or writable static storage. GCC stack reports show a largest individual frame
of 1,600 bytes in FramePipeline::try_apply; this is not a total call-chain,
interrupt or target stack bound.

## Candidate gate

The separate pinned Xenon workflow copies only original source and Makefile into
the isolated read-only, network-disabled, non-root container used in M2f.
It compiles seven translation units, produces a combined relocatable ELF
and stack-usage reports. Host tools audit architecture, expected original
symbols, writable static state, TLS/initializers and unresolved names.
Ordinary byte memory and explicitly recognized compiler arithmetic/register
helpers may remain for a final link; unexpected dependencies fail CI.
At M2h.1 no final linked executable was produced or run. Text reports include checksums,
allocated section sizes and maximum individual stack frame. Source identity
and provenance limitations are documented in M2f.

## Reproduce

```sh
make -j2 test
make test-json
make bench
make workload-object
python3 tests/audit_workload_object.py build/workload-core.o x86_64 build/workload
# Optional candidate compile if the exact pinned toolchain is installed:
make BUILD=build/candidate CXX=xenon-g++ ARCHFLAGS="-mcpu=cell -mtune=cell -m32 -mpowerpc64" workload-object
python3 tests/audit_workload_object.py build/candidate/workload-core.o ppc32 build/candidate/workload
```

Next: inspect actual candidate result, close any dependencies, consider
full combined static link with caller-provided storage and host-side soak.
Continue documented-interface feasibility; the supplied XEX outer metadata
does not establish a supported match/lifecycle/action interface. No change
to or execution of title binaries, no console execution, and no hardware
test request.

## M2h.1 verified target results

[Core 52023156281](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52023156281)
passed all four jobs, including the BXP1 hosted probe on Linux PPC32
(workspace 8,384 bytes) and PPC64 (8,392 bytes).
[Xenon candidate 52023156343](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52023156343)
passed; job logs show 6,228 executable and 24 read-only allocated bytes,
zero writable static bytes, and two ordinary external helpers: memcpy and
memset. The largest reported individual frame was 1,616 bytes, not a
complete stack bound. All original workload interfaces resolved.

## M2h.2 — close the remaining standalone link dependencies

Two intentionally simple original byte primitives implement only the
standalone test's remaining memory dependencies. They are not linked into
the hosted programs or any title runtime: the hosted test uses renamed symbols
and tests 3,640 bounded cases including unaligned spans and guard bytes.
The candidate-only final static link uses the same artificial linker layout
as M2f, overriding the entry symbol to bx_workload_entry. It requires a
caller-supplied valid stack, aligned writable raw storage and a separate
output span; size/alignment are exposed by this exact build. Six invalid raw
workspace arguments are rejected without output/storage mutation. The hosted
wrapper verifies that the raw entry returns the same BXP1 report as the typed
workspace. Local GCC static link passes (one RX segment, no external symbols,
no dynamic section, no relocations). No platform startup or console packaging
has been implemented. The final link CI audits the candidate ELF, never runs
it and publishes text diagnostics only. Candidate [52023502282](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52023502282)
passed. The actual Xenon GCC 16.2.0 combined object has 6,484 executable,
24 read-only and 0 writable static bytes; both memory imports resolve in
the final link. Final ELF audit: one RX load of 0x1a98 (6,808) bytes, entry
0x11870 at artificial link address, zero named undefined symbols, no dynamic
section or relocations. Stack largest individual frame remains 1,616 bytes.
[Receipt](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52023502282/artifacts/17940809021).
Core [52023502305](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52023502305)
all four green, and independent primitive experiment
[52023502409](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52023502409)
green. A local batch of 128 independent BXP1 hosted probe invocations also
passed (each checks three clean/fault replay pairs and raw/typed output equality
plus guard bytes). This is bounded host regression coverage, not an assessment
of actual Xenon timing or title runtime. The standalone link closure is
complete; physical testing is not necessary for remaining host preparation.
