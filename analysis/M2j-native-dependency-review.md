# M2j — actual native link evidence and original diagnostic font

## Verified native build

The PPC64 configuration-boundary fix, commit
[`ba2ff8eec62c8eb26b0d7d5e6f30ab6542d66067`](https://github.com/DaemonArchangel/bf3xenon/commit/ba2ff8eec62c8eb26b0d7d5e6f30ab6542d66067),
passed all six jobs:
[Linux GCC/Clang/PPC32/PPC64](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52873751056),
[pinned Xenon workload](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52873751043),
[standalone Free60 native compile and static ELF audit](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52873750909).
This confirms correction of the PPC64 test failure, not a proven GCC defect
or native runtime behavior.

The [fixed-commit text artifact](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52873750909/artifacts/18291742052)
download was verified against the published artifact SHA-256
`ca58b1dabcdfcebf1cc0f824282c978671d768056f75d05d02e3a103b32fbf63`.
The ELF audit records both the linked and converted image, a single
303,616-byte RWE load extent, unchanged allocated bytes, and entry
conversion 0x80005800 -> 0x5800. These are static file properties only.
The previous candidate included the upstream console font; do not deploy it.

## Actual retained dependency inventory

The new bounded host tool `tests/audit_native_link_map.py` correlates the
pinned GNU link map with the existing successful ELF audit. It distinguishes
archive selection from nonzero contributions within named, audited allocated
section extents (not debug data or discarded input sections). It requires
consistent section identities/ranges, selected members, validated direct
inputs, no overlapping nonzero contributions, bounded text and a passed
ELF receipt. It reports input contributions, not call graph reachability,
license compliance, full file provenance or native safety. The existing
native workflow builds from an isolated original/public-source tree.

Applied to the actual fixed-commit map (SHA-256
`b4c496639927619016871944f1c216bc5d5976d5600cf347fafcbd6dab258f12`):

| Archive | Selected members | With nonzero allocated contribution |
| --- | ---: | ---: |
| libxenon.a | 60 | 25 |
| libgcc.a | 3 | 3 |
| libc.a (Newlib) | 72 | 55 |
| libstdc++.a | 0 | 0 |
| libm.a | 0 | 0 |

18 direct objects are also enumerated, including upstream startup and
compiler CRT objects. The pinned upstream [library Makefile](https://github.com/Free60Project/libxenon/blob/261b721f15cb83dbe5d875c07b06130dfc298cc4/libxenon/ports/xenon/Makefile)
was matched to all 25 retained archive member source filenames and the
three directly linked Free60 CRT objects. Source header review found
the base [Free60/Broadcom notice](https://github.com/Free60Project/libxenon/blob/261b721f15cb83dbe5d875c07b06130dfc298cc4/libxenon/LICENSE),
additional [console driver notice](https://github.com/Free60Project/libxenon/blob/261b721f15cb83dbe5d875c07b06130dfc298cc4/libxenon/drivers/console/console.c),
[Broadcom USB source terms](https://github.com/Free60Project/libxenon/blob/261b721f15cb83dbe5d875c07b06130dfc298cc4/libxenon/drivers/usb/usbmain.c)
and [EDID source notice](https://github.com/Free60Project/libxenon/blob/261b721f15cb83dbe5d875c07b06130dfc298cc4/libxenon/drivers/xenos/xenos_edid.c).
The linked base archive selects the GPL-identified
[TinyEHCI source](https://github.com/Free60Project/libxenon/blob/261b721f15cb83dbe5d875c07b06130dfc298cc4/libxenon/drivers/usb/tinyehci/tinyehci.c)
but the map shows no nonzero allocated contribution from that member in
this build. This is not a determination about its headers or other sources.

More importantly, the actual retained console driver includes an upstream
[font header](https://github.com/Free60Project/libxenon/blob/261b721f15cb83dbe5d875c07b06130dfc298cc4/libxenon/drivers/console/font_8x16.h#L1-L8)
identified in its own notice as GNU GPL and derived from the Linux kernel.
The actual map contains its 4,096-byte nonzero allocated font data
contribution. Merely citing the base library notice would miss this
dependency. No native executable has been published; no project license
is selected or changed here.

## Original glyph replacement

To remove the observed upstream font dependency from the original probe
candidate, the workflow now verifies the upstream font blob identity
`4f69d9e5d9c6cf987c45272a944f662a87e2a2f0` and replaces only that header
in the temporary, isolated public-source copy. The generated table uses
independently authored 5x7 pixel patterns expanded to 8x16 cells. It has
95 distinct printable ASCII glyphs, blank controls and a fallback for
extended bytes. Glyphs used in BXH1 (especially zero, one and lower-case hex)
remain visually distinct. No upstream glyph data was copied. Neither the
rest of the SDK source, loader, startup behavior, report schema nor native
program logic is changed by this replacement.

Hosted coverage verifies all 34 distinct characters in the actual report
and error message, 256 cells, the complete generated table and exact font
SHA-256 `88cb5e8c5db984b0f5a844fd6b09ae020545ebac8e66a567ed1d4f4fa7b97071`.
It rejects three invalid/unbacked font address spans. The compile-only
workflow independently checks the linked 4,096-byte font symbol and exact
file-backed bytes against the original generated table in **both** ELF
images. The linker-map report and font-audit result are included in the
text-only static artifact. Font rendering remains untested on physical
hardware; the new build passed the native workflow as recorded below.

## Reproduction and remaining gates

```sh
make -j2 test
make test-json
make bench
python3 tests/audit_native_link_map.py LINK_MAP ELF_AUDIT
```

All local regression, JSONL, map and font tests passed; 23 malformed
map/receipt cases rejected. Both downloaded actual previous maps pass the
new correlation tool. The replacement font passed actual cross-build and byte checks. H0 is not
complete: review remaining transitive source/header and Newlib/GCC runtime
notices and provenance, and verify an
existing compatible launcher. The map shows platform configuration/storage
and hardware shutdown code is retained from public SDK components; merely
linking it does not show what executes, nor prove that startup/exit is safe
on the owner's machine. Review the normal SDK lifecycle and do not prescribe
firmware or loader modifications. No native binary distribution, physical
execution or title integration is authorized by this result.

## Actual replacement build: all six jobs green

Commit [190feb628f873e0151d8af6272baf4d973769928](https://github.com/DaemonArchangel/bf3xenon/commit/190feb628f873e0151d8af6272baf4d973769928):
[core four jobs](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52874880697),
[pinned original workload](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52874880699),
[native compile with ELF, dependency and font byte audit](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52874880729)
all passed. The [returned text artifact](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52874880729/artifacts/18292646036)
matched its published SHA-256
`41b3a4258acf739af973933096746c9585292759e8234699b400eccafe6b956f`.
Local map correlation was byte-for-byte identical to the CI report.
Archive counts and 303,616-byte load extent are unchanged; new font bytes
verified exactly in both retained ELF files. New linked/converted hashes:
`fc8328b786de994638c4aee8259bc3c82f58a13ea52ddd03c57ab34e7172c0de`
and
`44a7b395eae44b868b3d6623509dfc3e322d7e65b477cecce452a3cec2541ca8`.
Map digest unchanged because the contribution size and layout are unchanged.
The pinned [upstream toolchain build description](https://github.com/Free60Project/libxenon/blob/261b721f15cb83dbe5d875c07b06130dfc298cc4/toolchain/build-xenon-toolchain)
names GCC 16.2.0, Binutils 2.47 and Newlib 4.6.0.20260123. These are leads
for the remaining runtime archive source/notice provenance review, not a
complete build reproducibility or license certification. No native binary
distributed or executed; H0 remains open as above.
