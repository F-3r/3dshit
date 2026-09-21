# Development documentation

This directory contains material for maintainers and contributors. It is not
part of the user-facing product documentation in [`../docs`](../docs/README.md).

- [`design/`](design/) contains implementation designs, specifications, and
  deferred feature proposals.
- [`verification/`](verification/README.md) contains renderer and interpreter
  fixtures together with their checked-in evidence.
- [`reproducible-build.md`](reproducible-build.md) records build provenance and
  the hardened verification workflow.

Every verification example must remain associated with the verification or
design document that explains why it exists. User examples belong under
`docs/examples/` instead.
