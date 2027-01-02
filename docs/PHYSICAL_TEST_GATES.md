# Bulk physical test gates — when the owner approves

Owner directive: no game emulation, no Xenia. Native Xbox 360 hardware is
the source of runtime evidence. Original host/PPC tests and static compiler
audits continue until the next step genuinely requires native execution.
These are planned gates, not an installation guide or currently runnable
test suite. Never install the existing artificial ELF link artifacts on a
console; they do not implement a native launcher, console packaging or
title hooks. Do not use firmware/boot changes or unverified binaries for
these tests.

| Gate | Prerequisite | Evidence to keep | Stop condition |
| --- | --- | --- | --- |
| H0 Original probe packaging | Verified compatible native homebrew launcher, original probe, artifact identity | Exact build/commit, checksums, independent static link and dependency receipts | No verified launcher or runnable package |
| H1 Original independent probe | Owner approval and H0 | Raw BXH4 report (BXA/BXP/BXN/BXM/BXC); return code; architecture and ABI fields; exact clean/fault, motion and selected-engagement digests; guard/bounds results | Startup, ABI or report failure; do not continue into any title |
| H2 Native standalone profile | H1 | Per-stage timings, CPU and memory observations, repetitions/variance, clean/fault outcomes | Unstable results or resource/cleanup failures |
| I0 Actual provider evidence | Documented, permission-compatible interfaces and owner approval | Interface version, local authority and lifecycle semantics, provenance and independent readback contract | Missing interface/authorization or external service required |
| I1 Local session admission | H1 and I0, verified provider integration package | Session start result, local-only authority evidence, stable roster identity, cleanup result, error stage | Session cannot be started locally, cleanup uncertain |
| I2 Single-agent conformance | I1 and independent readback | Exact accepted ticks, generation-addressed commands, read-back events, explicit observable effects and shutdown | Receipt/readback mismatch, wrong actor, unexpected action, no/partial acceptance |
| I3 Scale and stability | I2 | Bounded population progression, time budgets, resource measurements, errors, repeat runs, clean shutdown | First failed stage; preserve evidence without proceeding |

M2i adds a [standalone native candidate build and bounded report](../analysis/M2i-native-candidate.md)
with a strict host verifier. The actual native compile/static ELF audit
passed, including after the PPC64 portability correction. M2j
[dependency review](../analysis/M2j-native-dependency-review.md) distinguishes
selected and retained archive members and replaces the upstream font in the
isolated build. The new candidate also passed compile, link-map and exact
font-byte checks. M2l adds a [native lifecycle and provenance review](../analysis/M2l-native-provenance.md):
all distinct actual linker LOAD objects/archives, reviewed source identities
and output hashes are correlated in a text-only receipt. Public SDK startup
is XeLL-specific and normal exit can reload XeLL, reboot or stop on a busy
thread; video selection may read configuration storage. H0 remains open:
complete linked runtime dependency source/notice provenance and verify an
existing compatible launcher before distributing or executing a package. The old callable ELFs remain
invalid for deployment.

M2k expands the bulk report to BXH2, including the complete original
synthetic motion regression. See [M2k](../analysis/M2k-integrated-native-probe.md).
Require version 2 for the new candidate; older BXH1 captures cannot establish
motion workload consistency. M3n expands the current candidate to BXH3
with distinct engagement counters/digest. M3o uses BXH4/BXC2 with
the same size and counters but the actual selected-engagement claim digest;
older BXH1/BXH2/BXH3 captures are historical only. Require version 4 for
the new candidate. The fifteen lines require at least 41 columns and 17
rows in the original display sink. No execution was attempted.
See [M3n](../analysis/M3n-engagement-control.md) and [M3o](../analysis/M3o-target-selection.md).

Only H0 is a host preparation gate. H1/H2 need a runnable original probe
and real console execution for authoritative native ABI/timing claims.
I1–I3 are conditional on I0, an evidence/permission gate that can be addressed
host-side and **cannot** be resolved simply by testing an arbitrary plugin on
hardware. No actual title-specific provider or integration package exists yet.

## Bulk reporting

- Identify the exact test build and console/environment configuration manually;
  never include keys, account details, raw game memory, executable dumps or
  personally identifying paths in logs.
- Each stage records PASS, FAIL or SKIPPED, reason, and bounded structured
  counters. Do not convert missing data into a success. A failed dependency
  prevents its dependent stages; independent safe stages may be grouped.
- Retain raw original probe records and existing golden fingerprints alongside
  a human description of observed native behavior. For provider tests, use
  the independent conformance status and cleanup result and keep observed
  effects separate from provider receipts.
- On a fault, stop the test and return to known-good state; do not retry
  uncertain command delivery. Retry cleanup only explicitly when appropriate.
- No clock change assumed. Native timings require actual measurements;
  compile size, Linux QEMU execution and synthetic workload results are
  not console performance evidence.

## Requested owner action now

None on the console. The useful missing input is a public or authorized
interface description for offline/local authority and bot lifecycle, if the
owner has access to a maintainer. Do not send more full ISOs merely to repeat
the completed metadata comparisons. Ask before acquiring new binaries or
taking any action on the console.
