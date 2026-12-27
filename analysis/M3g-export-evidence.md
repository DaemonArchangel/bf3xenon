# M3g — XEX export-declaration inventory and hardware-only runtime policy

M3f [core CI](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52134450869)
and [pinned Xenon compile](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52134450839)
all five jobs passed.

## Owner hardware decision

Physical Xbox 360 is the only runtime validation target for BF3Xenon.
No Xenia execution, instrumentation, compatibility workarounds or dependency.
Linux PPC32/PPC64 QEMU remains in CI strictly as an original-code ISA/ABI
proxy, not as an emulator of the retail title or console. Host-only work
continues until there is a concrete native dependency. Execute nothing on
hardware until the owner is back and gives the green light. Batch tests.

## New read-only evidence

The public XEX2 descriptions distinguish module flag bit 1, an export-table
field in the security descriptor and the optional PE named-export directory.
The inspector now reports only declaration states:
- title export flag set/clear;
- security export-table field nonzero/zero, or unknown if the security
  descriptor is too short for that field;
- named directory absent, empty, declared (both fields nonzero), or
  incomplete (exactly one field nonzero).

The optional record must fit within the outer header and must not overlap
the security descriptor. No export address, symbol, ordinal, address range,
payload decoding, security mechanism or function invocation is exposed.

Sources: [public XEX header and optional IDs](https://github.com/EthanMeep/xboxwiki/blob/master/XEX.md)
and [public XEX2 structure reference](https://github.com/emoose/xbox-reversing/blob/master/xbox360.py).
These sources were used solely for container field layout; no code, protected
title content or runtime emulator was imported.

Actual run on the eight owner-supplied unchanged XEXs: 8 successes, zero
failures, four exact stored-payload groups (unchanged M0 result). Each row
below applies equally to both discs; these are declarations, not runtime
capabilities.

| Module family | Security export-table field | Named export directory | Title export flag |
| --- | --- | --- | --- |
| Main | Nonzero | Absent | Clear |
| Splash | Nonzero | Absent | Clear |
| BuildInfo | Nonzero | Absent | Clear |
| Default/launcher | Zero | Absent | Clear |

Consequently six of eight containers have the nonzero security export-table
field and none contains the optional named-export directory. Main is a
candidate for requesting documentation about an authorized callable API;
the declarations do not establish what any table contains, how modules
interact, whether exports are available to external code or whether an
offline multiplayer provider exists. The absence of an optional named
directory does not prove there are no internal functions or entry points.
No actual function pointer/address is inferred. No title data added to CI.

## Integration implications / owner attention

The existing eight XEXs, lists and ZIPs suffice for this outer-metadata
investigation. Obtaining more of the identical disc payloads will not by
itself resolve runtime authority or permission-compatible access.

The next valuable input is documentation from a maintainer or rights
holder describing a supported local-match/authority interface, independent
agent enrollment, observation, command acceptance, readback, and cleanup.
The previously identified community-online project is a possible contact,
not a verified offline provider. Ask for documented interface/permission
information, not private game code, keys, leaked servers, or unverified
plug-ins. No contact made. A concrete supported interface is a prerequisite
to claiming or implementing a title-specific provider; a physical test of
an unrelated original probe does not establish it.

The initial physical test should validate an independently authored
standalone probe with a verified native launcher and an approved artifact
on the owner's console, then a documented local provider if one can be
established. The original ELF link artifacts are not console executables
or safe-to-install packages. See [bulk test gates](../docs/PHYSICAL_TEST_GATES.md).
No native test is requested at this point.

## Verification

```sh
make -j2 test
make test-json
make bench
./build/xex-inspect --jsonl /path/to/local/inputs/*.xex
```

All local tests passed, including original goldens, 4,644 extra synthetic
export-header bit mutations/truncations and declaration/bounds/overlap fixtures,
and JSONL coverage of absent/unknown/declared export states. No retail inputs
used in CI.
