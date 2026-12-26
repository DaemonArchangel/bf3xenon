# M2a — host-only architecture validation
Date: 2026-12-26

## Constraint
The owner is traveling and unavailable for hardware tests. No real console
testing is requested or implied by this checkpoint. Native-console deployment
and timing remain deferred until the owner is available.

## Previous checkpoint
M1 implementation commit 2fd96437556bbfb0a36606c44c5976ac9ec803db:
[workflow 52002664539](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52002664539)
verified completed successfully.

## Portable observation wire format

This is an **original synthetic workload format**. It is not a BF3 record,
runtime layout, or console ABI. All multi-byte fields are explicitly big-endian
and no bytes are accessed through misaligned typed pointer casts. No allocation
occurs in encoding or decoding. The decoder validates all fields and exact
length before assigning its result.

| Offset | Width | Description |
|---:|---:|---|
| 0 | 4 | ASCII BXO1 |
| 4 | 1 | version (1) |
| 5 | 1 | reserved, must be zero |
| 6 | 2 | observation count (0..128) |
| 8 | 8 | logical tick |
| 16 + 4i | 1 | health percentage (0..100) |
| 17 + 4i | 1 | four independent boolean flags, upper bits reserved |
| 18 + 4i | 2 | ammo quantity |

Maximum packet size: 528 bytes. A full snapshot in host memory is a different
representation; neither native padding nor native pointer size is serialized.
The encoder requires a non-overlapping caller-owned output buffer.

## Independent SPSC queue

Original fixed-capacity single-producer/single-consumer queue; no dynamic
allocation, 32-bit unsigned wrapping tickets, FIFO backpressure, one thread
owns each ticket. Release publication and acquire observation protect slot
ownership. Reset requires both workers stopped; multiple producers/consumers
are unsupported. Atomic lock-freedom is reported, not assumed. This is a
generic queue primitive, not a game-thread injection or title interface.

## Local test evidence

Optimized C++17 Linux/x86-64 build passed:
- 129 packet-size round trips (all counts 0 through 128);
- canonical known byte vector, unaligned buffer, invalid version/flag/count,
  malformed length, invalid health and reserved bits;
- 512-tick end-to-end encode/decode/schedule replay, golden digest
  `ce6a390fd9c7d8af`, matching M1;
- 100,000 threaded FIFO records at capacity 64, full/empty behavior and
  unsigned counter rollover near UINT32_MAX;
- existing 8,256 schedule combinations, 2,340 parser mutations, JSONL tests.

The same new probe and existing C++ tests passed under ASan/UBSan, with
LeakSanitizer disabled due to the traced execution host. The portable probe
also passed a separate local ThreadSanitizer run without reported races.
These tests are not a formal proof of absence of data races.

Reported local ABI values:

| Metric | x86-64 Linux |
|---|---:|
| Native endianness | little |
| Pointer size | 8 bytes |
| Agent state size | 24 bytes |
| Scheduler size | 3,104 bytes |
| Decoded snapshot size | 1,040 bytes |
| 32-bit queue index atomics reported lock-free | yes |

## PowerPC Linux cross-validation lane
CI builds four executables containing only original probes/tests with publicly
available Ubuntu 24.04 Linux cross-compilers, statically links, and executes
under QEMU Linux user-mode. The two targets are big-endian generic PPC32 and
PPC64; the portable test requires native byte order and expected pointer width,
then checks the same fixed golden replay, packet values, and threaded queue.
The jobs emit text validation reports, compiler version and ELF metadata.
No retail binary or proprietary SDK is used.

This is an **ISA and Linux ABI portability proxy**, not native Xbox 360
execution. Linux user-mode QEMU neither supplies the Xbox 360 OS/ABI nor
reproduces Xenon cache, memory ordering implementation, vector extension
details, hardware timings, or graphics. Actual console execution is deferred.
Local environment does not have the cross-compiler/emulator installed. Both
PPC jobs were separately verified successful for implementation commit
44ef7b63867db4d25ba8be733ffbf8ff5b737a58 in
[workflow 52007311945](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52007311945).
QEMU 8.2.2 executed actual ELF32 and ELF64 big-endian PowerPC Linux binaries.
Both reported all 129 packet sizes, 100,000 threaded records, 8,256 schedule
combinations, 2,340 parser mutations and identical replay digest. Ubuntu host
job also passed; macOS subsequently verified successful; all four M2a implementation jobs passed.

| Metric | QEMU PPC32 Linux | QEMU PPC64 Linux |
|---|---:|---:|
| Native endian | big | big |
| Pointer bytes | 4 | 8 |
| Agent state bytes | 24 | 24 |
| Scheduler bytes | 3,096 | 3,104 |
| Snapshot bytes | 1,040 | 1,040 |
| 32-bit queue index atomics reported lock-free | yes | yes |
| Replay digest | ce6a390fd9c7d8af | ce6a390fd9c7d8af |

Do not use QEMU timings as console estimates.

Public reference documentation:
- [QEMU user-mode emulation](https://www.qemu.org/docs/master/user/)
- [Ubuntu 24.04 PPC32 cross C++ compiler](https://packages.ubuntu.com/noble/g++-powerpc-linux-gnu)
- [Ubuntu 24.04 PPC64 cross C++ compiler](https://packages.ubuntu.com/noble/g++-powerpc64-linux-gnu)

## Reproduction

```sh
make -j2 test
make test-json
# On an Ubuntu host with the documented public tools installed:
make -j2 BUILD=build/ppc32 CXX=powerpc-linux-gnu-g++ LDFLAGS=-static portable-probes
qemu-ppc build/ppc32/test-portable big 4
make -j2 BUILD=build/ppc64 CXX=powerpc64-linux-gnu-g++ LDFLAGS=-static portable-probes
qemu-ppc64 build/ppc64/test-portable big 8
```

## Next host-only work
Verify cross CI, resolve any compiler or emulator regressions, and expand
original workload integration and deterministic boundaries. Native homebrew
toolchain/runtime selection and physical hardware validation remain separate.
