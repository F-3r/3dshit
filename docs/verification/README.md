# Verification artifacts

This directory contains checked-in visual evidence for completed roadmap work.
Each image is captured from the current source with the hardened ARM64 Linux
container and Xvfb workflow documented in `AGENTS.md`.

- `constants-staircase.png`: immutable constants driving the staircase layout,
  rotations, and palette in `examples/constants-staircase.3dshit`.
- `grouped-robot.png`: nested `robot/body`, `robot/arms`, and `robot/legs`
  groups applied to the six named parts in `examples/grouped-robot.3dshit`.
- `grouped-robot.inspect.json`: machine-readable grouping evidence generated from
  the current ARM64 Linux container with
  `./build/linux/3dshit inspect examples/grouped-robot.3dshit --json`. It records
  the six named parts and their nested `groupPath` values with no diagnostics.
