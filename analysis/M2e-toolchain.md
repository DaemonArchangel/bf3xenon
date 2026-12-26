# M2e — public toolchain review and freestanding architecture probe

## Evidence and boundaries

The previous M2d revision [52019704994](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52019704994)
passed all four Linux jobs, including ASan/UBSan and TSan. The independent
pipeline footprint was 7,360 bytes on PPC32 Linux and 7,368 bytes on PPC64
Linux. No console execution is implied.

Reviewed the public [Free60 LibXenon repository](https://github.com/Free60Project/libxenon)
and pinned [build script at dea952695dddd55ea36061535dc62f5c0210a7fd](https://github.com/Free60Project/libxenon/blob/dea952695dddd55ea36061535dc62f5c0210a7fd/toolchain/build-xenon-toolchain).
The script declares a Xenon target and C/C++ with Newlib; its declared source
versions at that revision are binutils 2.47, GCC 16.2.0, and Newlib
4.6.0.20260123. These are script declarations, not verified installed compiler
versions or a validated distribution. The second GCC configuration disables
threads, libatomic and sanitizer support, so a hosted Linux thread harness is
not directly transferable. Its auxiliary builds request 32-bit ABI and
64-bit PowerPC instruction eligibility and use a Cell CPU tuning option.
GCC's [PowerPC option documentation](https://gcc.gnu.org/onlinedocs/gcc/RS_002f6000-and-PowerPC-Options.html)
describes the instruction-selection flag; this does not prove native Xenon
calling convention or exact supported instructions.

The upstream script notes missing download verification for mirrors. Therefore
do not execute its mutable container tag or unverified source downloads as a
required CI dependency. The next host gate is a reproducible public toolchain
receipt (pinned revision plus verified distribution/source identities) and
a true candidate-compiler build of the independent probe. No proprietary
SDK, keys, title data, runtime integration, or console packaging is included.
QEMU [user-mode documentation](https://www.qemu.org/docs/master/user/main.html)
describes Linux syscall translation and possible guest/host memory-model
differences; the existing Linux jobs remain proxies.

## Original freestanding BXA1 probe

A small compiler-only source file uses no hosted headers, allocator, stdio,
thread library, C++ exception runtime, or console-specific API. It provides:

- An exact 12-byte canonical input (big-endian u32 and u64), with a 48-byte
  canonical report; explicit reads/writes use unsigned operations.
- Runtime endian, pointer/long sizes, alignment and a representative layout's
  offsets. These are the ABI of the compiler that generated the probe only.
- Rotate/add/carry behavior and aligned 32-bit acquire/release/CAS smoke checks.
  A separate non-inlined atomic routine makes disassembly inspectable. These
  primitive checks are single-threaded, not a hardware coherency test.
- Bounds and null rejection without output mutation; safe unaligned and
  overlapping byte spans because all input is consumed before writes.

The hosted test runs 4,126 arithmetic/primitive vectors (30 boundary pairs
plus 4,096 deterministic generated pairs), 63 rejected argument cases, one
independently computed canonical byte vector, and overlap/guard checks.
The original Linux x86-64 optimized test and freestanding object audit passed.
The local ABI reported 8-byte pointers/long, 8-byte u64 alignment, a 24-byte
representative layout and offsets 4/8/16. The object has both probe functions
defined and no unresolved runtime or library symbol.

CI compiles an audited relocatable object with GCC/Clang on x86-64, PPC32 and
PPC64 Linux, inspecting ELF architecture/endianness and symbols; the hosted
wrapper is executed separately with each compiler (including ASan/UBSan).
The PPC32 job also attempts a static-only object combining 32-bit ABI with
64-bit instruction eligibility, using the generic GNU Linux compiler. This
mixed object is **not** executed under qemu-ppc or labeled a native console
binary. Reports include disassembly and relocations. Audit permits the PPC64
ELFv1 linker-provided .TOC. anchor but no unresolved runtime/library symbol.

## Reproduction

```sh
make -j2 test
make test-json
make arch-object
python3 tests/audit_arch_object.py build/arch-probe.o x86_64
# With public Linux PowerPC cross-tools:
make BUILD=build/ppc32 CXX=powerpc-linux-gnu-g++ arch-object
python3 tests/audit_arch_object.py build/ppc32/arch-probe.o ppc32
make BUILD=build/ppc32-mixed CXX=powerpc-linux-gnu-g++ ARCHFLAGS="-m32 -mcpu=powerpc64 -mpowerpc64" arch-object
python3 tests/audit_arch_object.py build/ppc32-mixed/arch-probe.o ppc32
# Future: if a verified candidate Free60 compiler is installed, adapt flags
# from its audited configuration, checking actual object before linking:
make BUILD=build/xenon CXX=xenon-g++ ARCHFLAGS="-mcpu=cell -mtune=cell -m32 -mpowerpc64" arch-object
python3 tests/audit_arch_object.py build/xenon/arch-probe.o ppc32
```

The last command is a conditional build recipe, not a successful actual
Xenon toolchain run. Local execution environment lacks a Xenon compiler and
the public cross-toolchains; CI provides the Linux PPC validation. See M2e
workflow for new cross-target results.

## Next
M2f: verify public toolchain inputs and compile/link an original standalone
probe without hardware, inspecting executable layout and startup/output
requirements. M2g: independently defined versioned diagnostic/replay format.
These are still host-side tasks, not physical-hardware blockers.
