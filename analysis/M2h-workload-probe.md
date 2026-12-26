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
No final target executable is produced or run. Text reports include checksums,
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
