# M2i — original standalone native candidate preparation

## Evidence and scope

This is host-only preparation for physical gate H0, not a BF3 plugin or
console runtime test. The original M2f/M2h artificial callable ELFs remain
nondeployable. Physical execution requires the owner's explicit green light.

The public [Free60 libxenon README](https://github.com/Free60Project/libxenon/blob/261b721f15cb83dbe5d875c07b06130dfc298cc4/README.md)
describes a standalone homebrew library. The public
[XeLL Reloaded README](https://github.com/Free60Project/xell-reloaded#readme)
and [xenon-examples documentation](https://github.com/Free60Project/xenon-examples#readme)
describe loading its ELF applications on a console with an existing compatible
loader. This supports a candidate startup route independent of retail XEX
execution. It does not prove the owner's console has a working compatible
launcher. No installation or modification of the bootloader is requested.

Source revision 261b721f15cb83dbe5d875c07b06130dfc298cc4 matches the prior
compiler image's unsigned provenance statement. Upstream
[Test LibXenon run 51628599969](https://github.com/Free60Project/libxenon/actions/runs/51628599969)
successfully compiled the base library and cube example at this revision,
using its then-current public toolchain container. But
[Docker run 51628599953](https://github.com/Free60Project/libxenon/actions/runs/51628599953)
failed during the library image's auxiliary-libraries installation, after the
compiler image build passed. The base library itself and the full SDK image
are therefore distinct candidates; no unverified latest image is pulled.

The pinned [upstream build rules](https://github.com/Free60Project/libxenon/blob/261b721f15cb83dbe5d875c07b06130dfc298cc4/devkitxenon/rules)
and [link script](https://github.com/Free60Project/libxenon/blob/261b721f15cb83dbe5d875c07b06130dfc298cc4/devkitxenon/app.lds)
provide the startup/link/conversion convention. The public library's
[license](https://github.com/Free60Project/libxenon/blob/261b721f15cb83dbe5d875c07b06130dfc298cc4/libxenon/LICENSE)
permits redistribution subject to stated notices and conditions. Compiling
an exploratory candidate is not a completed redistribution review: verify
the exact linked dependencies and applicable notices before any binary
distribution. No upstream source or compiled SDK is committed.

## Bulk native probe design

- New `standalone::run` uses caller-owned constructed workspace and a bounded
  text sink. It runs the original BXA1 primitive report with guard/bounds
  checks; invokes BXP1 twice (clean/fault trace, raw-storage rejection,
  guards, repeatability); checks original waypoint planning, directional
  movement, localization holds, terminal arrival and stale/replaced actor
  rejection. All inputs are synthetic. No actual provider or title interface.
- BXH1 ten-line canonical capture contains 48 BXA1 bytes, 64 BXP1 bytes,
  a 16-byte BXN1 navigation record and explicit terminal status. The longest
  line has 40 ASCII characters. Host verification is bounded to 512 bytes;
  exact order, lengths, goldens, ABI plausibility and optional endian/pointer
  checks. No successful decode proves source provenance or actual display.
  A missing, duplicated, truncated or failed terminal report cannot pass.
- A native-only `main` uses the public video/console APIs, checks display
  capacity, constructs aligned storage and emits the same report. The
  app itself performs no disk/flash writes, title accesses, network operations
  or clock changes. The upstream bare-metal CRT and video driver do perform
  platform initialization; startup and effects remain unverified. The report
  is held for 20 seconds before normal CRT exit; the reviewed
  [upstream exit implementation](https://github.com/Free60Project/libxenon/blob/261b721f15cb83dbe5d875c07b06130dfc298cc4/libxenon/drivers/newlib/xenon_syscalls.c)
  may attempt XeLL reload or console reboot. Do not run this candidate yet.
- The separate CI workflow checks out the pinned public Free60 source, builds
  only its base library inside the previously pinned compiler image, and links
  original sources with that installed startup, library and link script.
  The container has no network, credentials, title data or Docker socket;
  read-only root and input, disposable output, bounded resources.
  Explicit CRT selection and checksums are recorded. The upstream ELF32
  conversion is audited separately from the old artificial link experiment.
  The audit checks bounded big-endian ELF32 PPC file/section/load geometry,
  absence of dynamic/interpreter headers, file-backed executable entry,
  original required symbols/CRT entry, exact allocated-section contents and
  address/entry conversion. RWX segment counts are reported, not treated as
  a modern OS protection guarantee. A conservative audit failure needs
  investigation, not bypassing its checks.
- The new workflow uploads only static text receipts/audits. No executables
  are published, run, packed as XEX or applied to the console. Full native
  candidate build/audit still needs to run in CI; native SDK/compiler are not
  installed on this host.

## Verification

Local `make -j2 test`, `make test-json`, `make bench` passed (including
existing schedule, adapter, navigation and motion goldens). The hosted runner
emits a repeatable 351-byte ten-line report, tests all ten sink failure points,
checks guards and all three sub-probes. Hosted workspace: 13,744 bytes
(not native memory evidence). Python independent report validation rejects
552 malformed captures. The synthetic ELF conversion audit rejects 602
malformed/inconsistent pairs; synthetic fixtures are not actual console files.
CI also runs the hosted report under Linux PPC32/PPC64 QEMU with explicit
big-endian/pointer-size verification. This is not title emulation.

Reproduce the **host-only** checks:

```sh
make -j2 test
make test-json
make bench
./build/test-standalone --report > build/standalone.bxh1
python3 tests/verify_standalone_report.py build/standalone.bxh1
```

M3j core and pinned-compiler workflows still showed all jobs queued when
checked. No failing job logs or completed new cross-architecture evidence
were available; do not report the latest checkpoint as green.

## Remaining H0 and integration gates

H0 is not satisfied: await native compile and actual ELF audit, review
the linked library provenance and notices, confirm supported launcher
configuration before the owner-approved physical phase, and prepare a verified
artifact identity. No hardware evidence can substitute for these host gates.
If H0 succeeds, H1 will capture this original bounded report using the
existing compatible loader only, followed by the separate H2 profiling gate.
Do not ask the owner to install/flash a launcher or change firmware.

No additional retail input is needed. Offline session admission and a
documented permission-compatible actual title provider (I0) remain separate
unresolved integration questions; this standalone probe does not address
Blaze, Frostbite lifecycle, input or authorization. Continue useful host-side
work without asking the owner for console execution.


## Follow-up dependency document check

At the pinned Free60 revision, the [base library LICENSE](https://github.com/Free60Project/libxenon/blob/261b721f15cb83dbe5d875c07b06130dfc298cc4/libxenon/LICENSE)
(blob `dfe5307618d8f54f82e83fed3606ee6325d60915`) permits redistribution under
notice/disclaimer retention and non-endorsement conditions. This is not a
complete linked-dependency audit: the upstream base archive contains additional
third-party components, and the selected compiler/runtime archives also need
review. Inspect actual linked members and applicable notices once the candidate
build is available. Keep returning text audits only; H0 remains open.


M3l follow-up: the compile-only workflow now copies the already generated
linker map to `link-map.txt` after regular-file and 16 MiB size checks,
hashes the copied map, and includes it in the static text artifact. This
provides actual link-member selection for the dependency review once CI
completes. The link command, native executable and report format are unchanged.


M2j follow-up: the actual native Free60 compile and static ELF audit
passed, including after the PPC64 portability fix. See
[M2j native dependency review](M2j-native-dependency-review.md) for the
verified artifact SHA-256, archive selection versus retained bytes,
original diagnostic font replacement and remaining H0 requirements.
