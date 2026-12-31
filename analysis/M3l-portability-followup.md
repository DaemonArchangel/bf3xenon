# M3l portability follow-up

On commit `1082c86827249b6a7e185cde7398ddba9da0faf4`, five of six jobs
completed successfully: Linux GCC, Clang (including sanitizer steps),
PPC32 Linux proxy, original Xenon workload compile, and native Free60
candidate compile/static ELF audit. PPC64 Linux proxy failed before
reaching goal-pool, bridge, or standalone tests:

- [Core CI](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52853518843):
  GCC 13.3.0, QEMU 8.2.2, test-route-follow line 89, valid
  `f.start(p, actor, 100, conf)` rejected.
- The same first assertion failed on M3j, M2i and M3k
  ([M3j](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52820777658),
  [M2i](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52824299630),
  [M3k](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52851830090)).
  Thus the failure predates M3l.

The six-byte FollowConfig value parameter is a suspicious call-boundary
difference on big-endian PPC64. Its fields have legal values at that call;
there is not yet an independent PPC64 reproduction identifying the exact
compiler-generated failure. Do not claim a proven compiler defect.
Both RouteFollower and MotionBridge now accept the config by const reference
and copy it into their own state, avoiding small aggregate-by-value passing
on this boundary. No changes to field meanings, validation, policy or motion
goldens. Focused regression covers constexpr/mutable lvalues, temporaries,
defaults, maximum legal values, and mutation of the caller's configuration
after the follower starts. Existing invalid configurations still reject.

Local `make -j2 test`, `make test-json`, `make bench`, and combined adapter
audit pass, preserving M3j/M3k/M3l goldens. The follow-up commit ba2ff8eec62c8eb26b0d7d5e6f30ab6542d66067 passed all six
CI jobs, including PPC64 ([core run](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52873751056)).
The exact compiler-generated cause is still not independently isolated.

## Separate native candidate milestone

[Actual native candidate compile/audit](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52853518831)
passed with the pinned Free60 revision and GCC image, using no title input.
The downloaded [static text artifact](https://github.com/DaemonArchangel/bf3xenon/actions/runs/52853518831/artifacts/18287850305)
matched GitHub's published SHA-256
`35aff0bb1e6c3df7cee28654374454fe922a8bd361a9acb2cf8552df8d7e17c5`.
The audit records actual big-endian PPC32 ELF entry 0x80005800 converted to
0x5800, identical allocated section contents and relative addresses, one
303,616-byte RWE load extent. Original linked ELF SHA-256
`7ddfde676db1dc3bd21efa63db5ebdd9aef14b8d3c20c85ba5b38a0dea69cb50`;
converted image SHA-256
`e75246653798393d43e6cd771b8eb1fe1465f4c97b035e306d3be6d0ef4deb9b`.
Map SHA-256
`92c1c6719c85273d0f91630731b9f147609e7acf13e4c815f4b90904f8b43cf8`.
These hashes identify the earlier compile only; a changed source build
requires its own receipt. No binaries were distributed or executed.
H0 still needs actual retained-dependency/notices review and compatible
existing launcher verification; actual in-game provider remains separate.
