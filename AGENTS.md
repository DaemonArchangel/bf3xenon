# BF3Xenon agent instructions

## Mission and boundaries

BF3Xenon's original stated goal is bots for BF3 on Xbox 360. The working
research scope is offline bot feasibility, using read-only metadata inspection
and independently authored generic AI prototypes. The console target is not a
cross-platform recompilation effort.
Keep original analysis and independently authored generic tools separate from game
inputs. This repository is public: do not commit original XEX/PE images, discs,
game assets, extracted code, signatures, cryptographic keys, proprietary SDKs,
private filesystem paths, or credentials. Do not reconstruct game content or
implement a title-specific replica. Use synthetic, original test cases in CI.
Preserve the supplied binaries unchanged outside the repository.

## Engineering conventions

- Prefer portable C/C++ (C++17 here), straightforward data structures, explicit
  endianness and bounded reads. POSIX-friendly build tooling; avoid host-specific
  assumptions unless isolated and documented.
- Treat external input as untrusted. Reject malformed sizes, offsets and duplicate
  headers; don't use packed-struct casts to read byte streams.
- No speculative facts in reports: distinguish observed metadata, interpretation,
  hypotheses, and unknowns. Header addresses are not observed runtime behavior.
- Tests must run without retail content. Batch related regression tests in each
  iteration. Run `make -j2 test` and `make test-json` (Python 3 test harness) before
  commits; add cases for every fixed parser bug. Use `make bench` for original
  scheduler workloads. Do not impose absolute wall-time CI thresholds.
- Keep source, synthetic tests, analysis results and design docs in their existing
  directories. No large dependencies without a concrete need.
- Prefer incremental milestones with measured results, not unsupported boot or FPS
  claims. Keep any generic architecture probes independent of protected titles.
- Update HANDOFF.md at each milestone and include commands, results, limitations,
  and the next gate. Update ROADMAP.md if the plan changes.
- CI must not fetch or use copyrighted title material.
- Owner directive: exclusively host-side work until the owner explicitly
  authorizes hardware testing. Maximize pre-hardware validation and
  reproducible independent synthetic workloads; no physical console test
  requests, console packaging, or claims of native execution in this phase.
  Linux PowerPC emulation is an ISA/ABI proxy, not native Xenon timing evidence.
  CI uses Linux GCC, Linux Clang with sanitizers, and Linux PPC32/PPC64 QEMU.
- Keep the pipeline single-producer/single-consumer, scheduler state consumer-owned,
  and reset stopped-world only. Preserve bounded buffers and canonical golden
  full-sequence replay checks; never silently skip rejected time steps.
- No project license has been selected; do not add one without owner direction.

## Repository map

`include/bf3xenon/` public metadata API; `src/` implementation and CLI;
`tests/` synthetic parser and decision-policy regression tests; `analysis/` measured results;
`docs/` roadmap and design; `.github/workflows/` tests on supported hosts.
