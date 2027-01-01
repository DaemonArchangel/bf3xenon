# BF3Xenon

Project objective (from the original README): bots for BF3 on Xbox 360.
The initial research target is offline bot feasibility, not a cross-platform
port. M0 establishes a
reproducible, read-only XEX2 metadata inventory and a portable analysis tool
using eight owner-supplied inputs. No original game binaries, assets, keys, or
extracted executable code are distributed here.

## Quick start

A C++17 compiler and Make are sufficient for core builds and tests. Python 3 is used only for the optional JSONL integration test. No SDK, crypto library, or proprietary
input is needed for the self-contained tests.

```sh
make -j2 test
make test-json    # optional; Python 3, metadata-only inventory tests
make bench        # original synthetic scheduler workload
make pipeline-bench # host-only pipeline stage and queue diagnostics
make arch-object    # independent freestanding relocatable object
make arch-link      # link-only callable ELF experiment, not runnable
make workload-object # integrated original workload partial link, not runnable
make workload-link   # independent callable original workload, not an OS executable
make adapter-object  # original generic provider interface, link-only
./build/test-standalone --report # original hosted bulk probe, not a console executable
./build/xex-inspect --help
# Optional: inspect your own locally supplied XEX files (never commit them).
./build/xex-inspect --jsonl /path/to/inputs/*.xex
```

The tool reads only the XEX2 outer metadata and compares stored payloads exactly.
It does not unpack, verify signatures, translate, or execute game modules.

- [M0 findings](analysis/M0-xex-feasibility.md)
- [All eight input fingerprints and metadata](analysis/xex_inventory.tsv)
- [M1 validation](analysis/M1-validation.md)
- [M2a architecture portability](analysis/M2a-portability.md)
- [M2b integrated pipeline](analysis/M2b-pipeline.md)
- [M2c concurrent recovery](analysis/M2c-recovery.md)
- [M2d workload profiling](analysis/M2d-workload-profile.md)
- [M2e toolchain and freestanding probe](analysis/M2e-toolchain.md)
- [M2f static link and toolchain discovery](analysis/M2f-link-and-toolchain.md)
- [M2g structured diagnostic traces](analysis/M2g-diagnostics.md)
- [M2h integrated original workload/compiler gate](analysis/M2h-workload-probe.md)
- [M2i standalone native candidate preparation](analysis/M2i-native-candidate.md)
- [M2k integrated standalone motion workload](analysis/M2k-integrated-native-probe.md)
- [M2j native dependency review and original diagnostic font](analysis/M2j-native-dependency-review.md)
- [M3a interface evidence and provider adapter](analysis/M3a-interface-evidence.md)
- [Metadata-only extracted disc inventory utility](src/disc_inventory.py)
- [M3c archive evidence and provenance check](analysis/M3c-archive-evidence.md)
- [M3d provider contract v2 and acceptance validation](analysis/M3d-provider-contract.md)
- [M3e actor lifecycle and generation-addressed commands](analysis/M3e-actor-lifecycle.md)
- [M3f provider conformance and independent readback](analysis/M3f-provider-conformance.md)
- [M3g read-only export declarations and integration evidence](analysis/M3g-export-evidence.md)
- [M3h community leads and provider evidence](analysis/M3h-community-evidence.md)
- [M3i original bounded route planner](analysis/M3i-route-field.md)
- [M3j independent route-to-motion control](analysis/M3j-route-follow.md)
- [M3k bounded shared destination scheduling](analysis/M3k-goal-pool.md)
- [M3l time-sliced policy to fresh movement](analysis/M3l-motion-bridge.md)
- [M3l portability follow-up and native build evidence](analysis/M3l-portability-followup.md)
- [M3m view-relative movement and neutral control](analysis/M3m-local-control.md)
- [M3n independent engagement control](analysis/M3n-engagement-control.md)
- [M3o deterministic target selection](analysis/M3o-target-selection.md)
- [Bulk physical test gates (no Xenia)](docs/PHYSICAL_TEST_GATES.md)
- [Read-only ZIP comparison utility](src/archive_inventory.py)
- [Research roadmap](docs/ROADMAP.md)
- [Agent instructions](AGENTS.md)
- [Current handoff](HANDOFF.md)

Build and tests are host-portable. Xbox 360 is the intended research target;
no retail executable modifications or console deployment have been performed.
The independently authored bot-policy reference operates only on synthetic
observations and is tested separately from the XEX inspector.

The architecture CI also cross-builds original test probes for big-endian PPC32
and PPC64 Linux and runs them under QEMU. The separate M2i native candidate
workflow has passed a Free60 standalone ELF build and static audit; no native
execution or deployable artifact has been verified or published. No Xenia or retail-game emulation is used; real hardware is the
sole runtime validation target. No physical console testing is requested while
the owner is away or before the owner authorizes it.

## Acknowledgments

Thanks to the BF3 Resurrection community for multiplayer research guidance
and [SanDiegoLAN / Battl3Bots](https://github.com/SanDiegoLAN/BF3_BotMod)
for the publicly documented bot-system reference. These are independent
community projects, not BF3Xenon dependencies or endorsements.
