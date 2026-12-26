# M2f — static callable link and public toolchain discovery

M2e [run 52020575649](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52020575649)
passed all four Linux jobs. M2f extends the independently authored BXA1 probe
with a fixed-vector callable entry and a link-only ELF. The entry requires a
valid caller-provided ABI stack and output span of at least 48 bytes; it returns
a status and never invokes operating-system services. The artificial link
address is not a console memory map. This ELF is not a runnable OS program or
a native Xbox 360 package.

The audit requires a static executable of the expected architecture and byte
order, one read/execute load segment, no writable allocated sections, correct
entry symbol inside the segment, defined probe functions, no unresolved
named symbols, relocations, interpreter, TLS or dynamic section. The generic
script deliberately excludes PPC64 ELFv1, where a callable symbol can be a
function descriptor rather than a direct code address. Linux PPC64 hosted
wrapper execution and relocatable-object audit remain in CI.

Local GCC: all core tests, JSONL integration, scheduler benchmark and
x86-64 static link audit passed. Hosted fixed-vector entry matches the
canonical 48-byte report and rejects all 48 shorter capacities and a null
buffer without mutation. The existing 4,126 vectors, 63 rejected bounds,
pipeline goldens and 21 workload profiles remain green. CI extends link-only
audit to Clang, PPC32 and mixed-width PPC32. All four core CI jobs passed in [run 52021432916](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52021432916), including the PPC32 and mixed-width link audits; neither host ELF nor QEMU proves the console ABI.

## Public toolchain

The upstream Free60 repository advertises a public toolchain image. A
separate metadata-only workflow resolves its tag, verifies the hash of the
manifest/index and selected linux/amd64 configuration, and records declared
layer identities. It never downloads or runs layers. Registry resolution is
an external host dependency and separate from core CI. Content identity alone
is not proof of toolchain provenance. A candidate compiler build requires
verified provenance, a pinned digest and an isolated build of only original
source without secrets or title material. The Xenon compiler is not installed locally; isolated candidate CI has now
successfully compiled and linked the original probe (see result below). No
console packaging or native execution is claimed.

## Reproduce
```sh
make -j2 test
make test-json
make bench
make arch-link
python3 tests/audit_arch_link.py build/arch-probe-link.elf x86_64
# Registry metadata only, requiring internet:
python3 tests/resolve_toolchain_image.py
```

## Integration evidence
Generic synthetic decisions, time slicing and observations work, and Linux
PowerPC proxies verify the original tests. Outstanding game-specific interfaces:
offline match initialization and local authority; independent bot spawn/despawn,
perception, navigation, movement, and action delivery; native platform ABI,
runtime memory/timing and real match behavior. The eight XEX outer metadata
inventories do not demonstrate any of these runtime interfaces. Campaign AI
presence is not evidence of offline multiplayer integration or a supported
interface. No title-specific runtime implementation or reconstruction has
been attempted. Continue independent M2g diagnostic and replay development
while M2f toolchain discovery proceeds; there is not yet a physical test
dependency that blocks all host work.

## Candidate identity and experimental CI

Discovery [52021432878](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52021432878)
passed. Independently retrieved registry manifest/index and config bytes match
their SHA-256 hashes. The amd64 image manifest is
`sha256:e22e7f62f110b7cda0ea85d7f581ce4b0efaed58af9b81371ff975fa99616b49`,
index `sha256:81579a91b7608c284a7d4b6051c1fdd3d89bc01a4b32b060bf1915d1927d14a7`,
config `sha256:f5569425d9ec1623db52e06d3409b327b2fca6ca7c47f2ec5ba7fad8c398d871`.
The linked OCI provenance statement
`sha256:b5ee8888c71efe52fe9ae4eee1afe6fc94c515ce508d911bb976c5b3b7a52704`
hashes correctly and names the selected manifest as its subject. It declares
[Free60 revision 261b721f15cb83dbe5d875c07b06130dfc298cc4](https://github.com/Free60Project/libxenon/tree/261b721f15cb83dbe5d875c07b06130dfc298cc4)
and the repository contains the matching Dockerfile and publishing workflow.
The statement is not independently signature-verified and does not verify
all downloaded source dependencies; it supports a pinned candidate experiment,
not a reproducible from-source supply-chain claim.

The separate candidate workflow uses only that manifest digest, a disposable
runner, no container network, read-only root, no capabilities, non-root UID,
bounded resources, read-only copies of four original files and an isolated
output directory. No checkout, credentials, original game inputs, SDK or
Docker socket enter the container. Candidate outputs are inspected by host
readelf and never executed. This is a compiler/link experiment, not a
console executable or a physical-test prerequisite for independent M2g work.

Result: [candidate CI 52021663042](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52021663042)
passed every step. Verified job logs show xenon-g++ GCC 16.2.0, successful
ELF32 big-endian PowerPC relocatable-object audit and static link audit,
callable artificial ELF entry 0x10228, one RX segment, no unresolved runtime
symbols or dynamic sections. The text receipt (including checksums) is in
[artifact 17941065671](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52021663042/artifacts/17941065671).
Core [52021662989](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52021662989)
also passed all four Linux jobs. This clears the M2f compile/link candidate
gate, not native execution, startup, console packaging or timing.
