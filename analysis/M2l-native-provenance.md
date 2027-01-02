# M2l — native lifecycle review and candidate identity

## Scope

The candidate is original homebrew, not a BF3 plugin. These checks operate
on the original/public-source host build only. H0 is still open, and I0
(actual permission-compatible local multiplayer authority and provider
interfaces) is unchanged. Nothing has been executed on console hardware.

## Pinned SDK lifecycle: source review, not a hardware observation

Review applies specifically to Free60Project/libxenon commit
[261b721](https://github.com/Free60Project/libxenon/tree/261b721f15cb83dbe5d875c07b06130dfc298cc4).
The following conclusions describe the upstream source, not behavior
measured on the owner's installed loader or motherboard:

- [Startup assembly](https://github.com/Free60Project/libxenon/blob/261b721f15cb83dbe5d875c07b06130dfc298cc4/libxenon/startup/xenon/startup_from_xell.S)
  implements the XeLL entry convention, configures processor translation
  and execution state, and registers frame information and constructors
  before the CRT entry. [CRT1](https://github.com/Free60Project/libxenon/blob/261b721f15cb83dbe5d875c07b06130dfc298cc4/libxenon/startup/xenon/crt1.c)
  checks arguments and invokes the normal C runtime exit with main's result.
  This is a loader-specific contract, not a dashboard XEX or a normal Linux
  process.
- The candidate conditionally initializes video via the public SDK, then
  initializes and clears its diagnostic console. The upstream
  [Xenos driver](https://github.com/Free60Project/libxenon/blob/261b721f15cb83dbe5d875c07b06130dfc298cc4/libxenon/drivers/xenos/xenos.c)
  configures hardware display registers and can inspect console configuration
  during automatic mode selection. The
  [configuration driver](https://github.com/Free60Project/libxenon/blob/261b721f15cb83dbe5d875c07b06130dfc298cc4/libxenon/drivers/xenon_nand/xenon_config.c)
  accesses console configuration through hardware-dependent storage paths.
  The original probe does not request persistent-storage writes, but it
  cannot be described as having no hardware or storage interactions.
- [Newlib glue](https://github.com/Free60Project/libxenon/blob/261b721f15cb83dbe5d875c07b06130dfc298cc4/libxenon/drivers/newlib/newlib.c)
  dispatches process exit to [the platform syscall implementation](https://github.com/Free60Project/libxenon/blob/261b721f15cb83dbe5d875c07b06130dfc298cc4/libxenon/drivers/newlib/xenon_syscalls.c).
  The latter reports the exit code, checks outstanding hardware thread
  tasks, quiesces Ethernet/USB and clears the data breakpoint. A busy-thread
  branch stops in a loop. Otherwise it selects single-thread mode and
  attempts to reload an existing XeLL; if none of the expected loader
  checks succeeds it requests a reboot. The exit path's loader-memory
  checks/reload are not evidence of a flash write, but neither are they
  an ordinary return to the dashboard or a validated safe lifecycle.
- The original screen callback cannot report display-side failure. The
  output must eventually be captured before the upstream exit and the
  subsequent recovery behavior observed separately. Do not deliberately
  exercise failure branches, modify boot firmware, or assume the installed
  loader is compatible. No hardware execution before owner approval.

The reviewed sources, build rules, runtime patch and notices are pinned by
Git blob and raw SHA-256 in the new provenance output. This review is not
a full source/call-graph audit, runtime dependency notice clearance,
reproducible toolchain build, or confirmation of installed XeLL support.

## Candidate identity gate

The build script now hashes all distinct actual GNU map LOAD inputs while
they still exist in the isolated compiler environment. This includes
original objects, all five archives (even if they contribute zero bytes),
the three public SDK startup objects, and the compiler's own CRT objects.
It rejects link inputs outside the original object directory or isolated
SDK/compiler trees. No input binaries are exported.

The host provenance checker recomputes the link-map correlation, requires
the same complete input inventory, checks the SDK hashes against the
independent build receipt, checks the linked/converted/map SHA-256 against
both their actual files and the passed static receipts, checks project and
upstream pins and the original font result, and verifies 18 reviewed source
blobs in the pinned checkout. It publishes a deterministic text JSON
receipt (followed by a pass marker) with status **compile_static_only**,
not an authorization to install or launch anything. Hashes identify the
observed build inputs; they do not authenticate the compiler image's
source or show that all linked code is safe, reached or properly licensed.

Local synthetic coverage includes 27 rejection cases (wrong identity,
missing/duplicate/unknown inputs, changed output, map or SDK evidence,
source mutation, symlink, and lost or mismatched audit markers).
The actual CI cross-build passed the new identity gate (see below).

## First measured build and fixed runtime identity baseline

Commit [eb7dfec](https://github.com/DaemonArchangel/bf3xenon/commit/eb7dfecd6e8efc989dd445e6f8af865986b8f3d5)
passed all six jobs:
[core four lanes](https://github.com/DaemonArchangel/bf3xenon/actions/runs/53248441474),
[pinned Xenon workload](https://github.com/DaemonArchangel/bf3xenon/actions/runs/53248441490),
[native static build](https://github.com/DaemonArchangel/bf3xenon/actions/runs/53248441655).
The native job passed all four static checks, and its
[text-only artifact](https://github.com/DaemonArchangel/bf3xenon/actions/runs/53248441655/artifacts/18444863999)
contains the new provenance output. The actual log reports 27 LOAD inputs
(17 original objects, five CRT objects, five archives), 18 reviewed source
identities, relative entry 45,568 and 401,920 load-memory bytes. No binary
was published. The observed immutable compiler image config matches the
independently retrieved M2f OCI config. The six compiler-image-provided
runtime inputs (four archives, two CRT objects) now have exact expected
SHA-256 baselines in the host checker, so a valid-looking but different
compiler config or runtime file rejects instead of silently changing the
candidate. The original objects and separately built public SDK archive
are identified per-build rather than frozen to a previous program.
This remains a byte identity baseline, not proof of runtime source
correspondence or redistribution approval.

## Next gates

H0: reconcile Newlib/GCC archive notice/source provenance, establish
compatibility with an already-installed launcher and review any remaining
platform lifecycle concerns. Only H1 can establish that native startup,
diagnostic capture and exit actually work on the target hardware; H2
requires native timing. I0: obtain documented permission-compatible
offline session authority, player lifecycle/observations, input and
independent readback. Native execution alone would not supply those
missing interface contracts. Keep H0 and I0 independent.
