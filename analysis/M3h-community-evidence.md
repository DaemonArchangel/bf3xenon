# M3h — community leads and provider evidence (2026-12-27)

## Source and attribution

Thanks to the BF3 Resurrection community for the multiplayer research lead
and to SanDiegoLAN for the Battl3Bots (formerly BF3 BotMod) project. These
are independent community projects, not BF3Xenon dependencies, affiliates
or endorsements.

The owner relayed an exploratory report of a console-hosted multiplayer
match with external matchmaking/menu services still present, and of an
artificial player responding to input on the console. This is a secondhand
report, not a reproduced result or an authorized Xbox 360 interface
specification. Fully disconnected operation was not demonstrated.
No addresses, implementation, binary modifications or private correspondence
are reproduced here.

## Public Battl3Bots reference

Repository: [SanDiegoLAN/BF3_BotMod](https://github.com/SanDiegoLAN/BF3_BotMod).
Reviewed public repository metadata, complete tree inventory, documentation
and build description at commit [`b3b01b1c9235e4c49c90105d5a3025c859d20730`](https://github.com/SanDiegoLAN/BF3_BotMod/tree/b3b01b1c9235e4c49c90105d5a3025c859d20730).

- The [README](https://github.com/SanDiegoLAN/BF3_BotMod/blob/b3b01b1c9235e4c49c90105d5a3025c859d20730/README.md)
  describes dedicated-server bots, objective play, vehicles, team support and
  multiple modes. Its per-map navigation data is distributed separately.
- The [installation notes](https://github.com/SanDiegoLAN/BF3_BotMod/blob/b3b01b1c9235e4c49c90105d5a3025c859d20730/BF3-BotMod-beta/README.txt)
  require a particular PC server build and warn of incompatibility with others.
  They describe automatic navigation surveying for maps not already covered.
- The [build description](https://github.com/SanDiegoLAN/BF3_BotMod/blob/b3b01b1c9235e4c49c90105d5a3025c859d20730/BF3-BotMod-beta/files/BotMod/build.bat)
  targets 32-bit Windows via MinGW and builds DLLs. This is not the Xenon
  PowerPC ABI, loader or console runtime.
- GitHub repository license metadata is null; the complete reviewed tree
  contains no explicit license file. The recommendation to consult this
  repo is not a verified grant from its rights holders to copy/redistribute
  code. Treat as a documentary reference unless suitable permission and
  provenance are established. No mod source, binaries, configuration,
  navigation data or underlying game files were imported, built or executed.

## Implications for the independently authored provider contract

| Capability | Current evidence | Still needed |
| --- | --- | --- |
| Local authority | Community report of console hosting with external menu/matchmaking services | Documented local session admission, proof of offline authority without external services |
| Match lifecycle | Community report and separate PC dedicated-server documentation | Console interface/version, start/end and cleanup semantics |
| Agent lifecycle | Report of a visible artificial player responding to input | Documented creation/destruction, stable slot identity, respawn/instance semantics |
| Observations | PC mod documentation describes behaviors, not a console observation API | Permission-compatible observation and identity contract |
| Command delivery | Report of artificial player movement; PC mod describes bot behavior | Documented console interface, exact tick/actor acceptance, independent readback |
| Navigation | PC mod describes automatic surveying; no verified console route interface | Independent generic navigation design, documented position/route observations and movement semantics |

The reports make local hosting and artificial player control more plausible,
but do not establish any of the required provider-v3 capabilities. Keep the
existing contract and independent witness; no address inference, Windows
offset translation, or dynamic title integration is justified.

## Next gates

1. Seek shareable console-specific interface documentation and explicit
   reuse permission from the relevant authors where needed. Prioritize local
   session admission independent of matchmaking, agent lifecycle, input
   semantics, observation and effect readback. A separately maintained
   community service is not proof of offline mode.
2. Continue independently authored navigation/control and resource-budget
   work only where host-side evaluation is genuinely useful; no reproduction
   of existing game code, levels or map navigation data. Keep original
   standalone probe packaging preparation separate from the mod reference.
3. If suitable interface evidence is obtained, evaluate a bounded
   permission-compatible provider against the existing conformance harness.
   Keep real execution for the owner-approved physical gates.
4. No further game-file intake, Xenia use, or physical testing is requested
   by this checkpoint. Native deployment and in-game effects remain unverified.

## Regression verification

Local `make -j2 test`, `make test-json` and `make bench` passed unchanged.
This checkpoint is documentation-only; no implementation was imported.
