# M0: executable-container feasibility (2026-12-26)

## Method and scope
All eight supplied files were read locally and independently fingerprinted with
SHA-256. The XEX2 fixed header and selected optional records were parsed as
big-endian fields, including execution info, original PE name, preferred
image base, entry point, security-declared image size, format flags,
import-library name table, static-library descriptors and timestamp. Payloads
were compared directly from each declared payload offset through EOF and
hashed separately. No encrypted/compressed image was unpacked or executed.
No signature verification was performed.

## Identity and two-disc equivalence

- Title ID: `45410950` on every file.
- Campaign: disc 2/2, media ID `511536A8`.
- Multiplayer: disc 1/2, media ID `61C746D7`.
- Raw execution/base version fields: `0x00000005` throughout. These are not
  asserted to be a human-facing patch version.
- Each matching pair has a different whole-file SHA-256, but the same stored
  payload SHA-256 and byte-for-byte matching stored payload.
- Differences are confined to the security-info record and execution-info record.
  Exactly 5 differing execution-info bytes per pair correspond to media ID and
  disc number. Security record differences are 291 or 292 bytes, not interpreted
  further. No other bytes differ within the outer headers.
- All eight declare encryption code 1 and compression code 2 (normal encryption
  and normal compression in the XEX2 format). No plaintext code was observed.

| Pair (both discs) | File bytes each | Payload offset | Payload bytes each | Differing header bytes |
|---|---:|---:|---:|---:|
| Default.xex | 573440 | 0x1000 | 569344 | 297 |
| Engine.BuildInfo.xex | 561152 | 0x1000 | 557056 | 296 |
| BF.Splash.xex | 6500352 | 0x2000 | 6492160 | 297 |
| BF.Main.xex | 8658944 | 0x4000 | 8642560 | 296 |

The four groups represent 16,261,120 stored payload bytes (about 15.51 MiB).
File inventory covers all eight files individually; see [xex_inventory.tsv](xex_inventory.tsv)
for exact per-file and per-payload SHA-256.

## Module-by-module interpretation

Values below are shared between the two discs, except media ID/disc number.
Roles are inferred from original PE names and library metadata, not a proven call graph.

| Module | PE name | Flags | Preferred base | Entry field | Image size | Timestamp (UTC) |
|---|---|---|---|---|---:|---|
| Default | BF.Launcher_Xenon_Retail.exe | 0x1 | 0x82000000 | 0x82017B98 | 0.75 MiB | 2011-10-01 20:08:37 |
| BuildInfo | Engine.BuildInfo.dll | 0x9 | 0x89000000 | 0x89010E90 | 1 MiB | 2011-10-01 20:08:44 |
| Splash | BF.Splash.dll | 0x9 | 0x83480000 | 0x83CBFF00 | 9.5625 MiB | 2011-10-01 20:08:53 |
| Main | BF.Main.dll | 0x9 | 0x82D80000 | 0x838B6040 | 20.875 MiB | 2011-10-01 20:11:40 |

- **Default:** title module (flag bit 0). Name indicates launcher. The import-name
  table lists xam.xex and xboxkrnl.exe; static descriptors include XAPILIB and
  XBOXKRNL but no D3D or audio library in this header.
- **BuildInfo:** title DLL (bits 0 and 3); only xboxkrnl.exe appears in its import
  name table. Its name suggests build metadata or services. Its real function,
  exports and dependencies on other title modules are not known.
- **Splash:** title DLL. Static descriptors include D3D9, D3DX9, XGRAPHC,
  XAUDIO2, XAPOBA, XONLINE, XNET and media libraries. Its name suggests splash
  functionality, but exact lifetime and responsibilities are unknown.
- **Main:** title DLL and largest declared image. D3D9LTCG, D3DX9, XGRAPHC,
  XAUDIO2, XHV2, XONLINE, XNET and XPARTY point to substantial graphics, audio,
  media and online-related integration. Static descriptors do not prove every
  library's functions are used at runtime.

The sum of declared image sizes is 33,751,040 bytes (32.1875 MiB), not a measured
working set. Main preferred range [0x82D80000, 0x84260000) overlaps Splash
[0x83480000, 0x83E10000); the latter lies wholly inside the former if both
preferred bases and declared sizes are taken literally. Distinct lifetimes,
relocation, or another mapping strategy are possibilities. Do not make a runtime
load-order claim from preferred addresses alone.

## Offline bot feasibility

The repository's original README states "Bots for BF3 on 360." That is the
actual research target, not a port to ARM64 or x86-64. The identical main
payload is good evidence that both disc variants share the same stored
executable content, but does not establish shared gameplay modes or accessible
AI. Header data cannot reveal whether multiplayer simulations expose a local
authority model, NPC control, navigation, spawning, or an offline match flow.
Campaign AI presence would not by itself demonstrate reuse in multiplayer.

A useful original decision-policy kernel can be implemented and tested
independently, but successful linkage to any existing game would require
additional evidence, permission-compatible interfaces and console validation.
M0 supplies a deterministic allocation-free reference policy with synthetic
observations, not a working bot implementation inside the game.

## Feasibility assessment

| Area | Judgment | Evidence or missing evidence |
|---|---|---|
| Input identification | Good | 8/8 parsed; 4 exact stored-payload pairs |
| Metadata tool portability | Good | Standalone C++17, Linux host build/tests passed |
| Executable internals | Unverified | No plaintext image, sections, imports by ordinal, or function graph studied |
| CPU/ABI compatibility | Nontrivial | Native Xenon target; generic original code would need an appropriate PowerPC toolchain and validated console ABI |
| Graphics | High research complexity | D3D9LTCG/XGRAPHC descriptors; actual command streams and shader behavior unavailable |
| Audio/media | Nontrivial | XAUDIO2/XAPOBA and media descriptors; no runtime evidence |
| Content/online systems | Unknown | No disc filesystem, service contracts, or data supplied or analyzed |
| Performance | Unknown | No measured runtime frame, CPU or GPU timings |

The inventory validates a tractable first step in format and architecture
compatibility research. It does not establish feasibility of multiplayer bots, stock-clock performance, or game integration. Independent bot-policy and platform workloads should be evaluated on synthetic/homebrew inputs before making runtime claims.

## Public format references

- [XEX2 format overview and optional record structure](https://reverseengineering.wiki/index.php/Format%3AXEX2_%28Xbox_360_executable%29)
- [Xbox 360 XEX header module flag reference](https://github.com/EthanMeep/xboxwiki/blob/master/XEX.md)
- [Xenia's XEX container implementation](https://github.com/xenia-project/xenia/blob/master/src/xenia/cpu/xex_module.cc)

These references describe the public format; no third-party implementation code
was copied into the tool.
