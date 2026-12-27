# M3c — owner archive provenance and shared-component comparison

## Observed, 2026-12-27

The owner supplied two directory inventories (macOS stat output), two ZIPs of
TOC files, and two ZIPs with three shared components each. The four ZIPs were
read only, with no extraction, decryption, payload interpretation or execution.
All member reads completed with ZIP CRC checks and SHA-256 comparison; no
payload bytes, archive members, full inventories or raw digests are published.

The inventories show 98 campaign files (7,058,117,304 bytes) and 105
multiplayer files (7,700,645,917 bytes). There are 72 same-path/same-size
files, 26 campaign-only and 33 multiplayer-only. Equal size is not content
identity. These counts include ordinary filesystem metadata files present
in the listings. Prior XEX outer inspection established four exact
stored-payload groups across eight inputs, not runtime equivalence.

| Scope | Campaign | Multiplayer | Shared equal-size SHA-256 matches | Shared same size, different hash | First-only | Second-only |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| TOC ZIPs as delivered | 45 | 32 | 31 | 1 | 13 | 0 |
| Shared component ZIPs | 3 | 3 | 2 | 1 | 0 | 0 |

## Provenance check matters

The campaign inventory lists 29 TOCs, all present in its ZIP at the listed
sizes. Its ZIP also contains 16 extra TOCs: all 16 match paths and sizes in
the multiplayer inventory and archive. The multiplayer inventory lists
32 TOCs, all present in its ZIP at the listed sizes, with no extras.
The *original inventory* therefore has 16 common TOCs, 13 campaign-only
and 16 multiplayer-only. Do not treat the campaign ZIP as a faithful
campaign-only snapshot; archive accumulation or mixed source directories
are possible explanations but not established. No re-upload is required
for this conclusion. The shared-component ZIPs contain the requested three
files at the sizes in their respective inventories.

## Meaningful negative result

The two shared bundle files and their companion indices have matching
SHA-256 digests between discs. The two remaining changed files
(the layout index and initialization filesystem container) have equal lengths
of 2,206 and 150,235 bytes respectively. A straightforward positional
byte comparison of each bounded, CRC-checked pair found exactly 20
different bytes, all in the same short leading region of each file; all
remaining positions match. The 20-byte regions are not equal to one
another within either disc. No raw values are recorded and their
semantics are unknown. In particular, these observations do **not**
establish distinct mode-specific initialization configuration, a title
API, an AI factory, authoritative local matchmaking, navigation data
availability or executable behavior. Metadata differences do not
establish a provider.

## Reproduction and tests

New portable standard-library ZIP audit, with compressed/expanded budgets,
member counts, normalized path validation, regular file checks, CRC checking
and SHA-256 comparison. It reports aggregate counts without extracting
or publishing contents. Optional macOS stat-listing coverage distinguishes
missing entries, extra entries and size conflicts.

```sh
python3 src/archive_inventory.py first.zip second.zip
python3 src/archive_inventory.py first.zip second.zip \
    --stat-listings first.txt second.txt --suffix .idx
make -j2 test
make test-json
make bench
```

The local core and Python test suites and benchmark pass. The ZIP regression
uses only independently created synthetic archives, including same-size
different-content pairs, malformed file names, type/duplicate conflicts,
coverage discrepancies, size-budget violations and corrupted CRCs.
No retail data is required by CI.

## Next gate

The useful host-side conclusion is narrower: neither these file hashes nor
the stored XEX payload matches establish how to instantiate an authoritative
local match, obtain observations, or enroll and control independent agents.
A documented, permission-compatible runtime/provider interface (or evidence
that none is available) remains the central feasibility question. Continue
original independent diagnostics and provider validation where supported;
do not infer runtime calls from static archive metadata, reconstruct protected
game code or content, or request a console test simply because these
archives cannot establish that interface.
