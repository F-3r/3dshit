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
- `versioned-signal.png`: the eight-part explicitly versioned signal rendered at
  1280x720 under Xvfb in the hardened ARM64 Linux container.
- `versioned-signal.inspect.json`: the corresponding in-container CLI inspection;
  it records JSON `schemaVersion: 1`, selected `languageVersion: 1`, eight parts,
  and no diagnostics.
- `conditional-parade.png`: nested `if`/`else`/`then` branches selecting a
  sphere leader, cone guide, and cube column inside bounded repetition.
- `conditional-parade.inspect.json`: the corresponding in-container CLI
  inspection; it records the nine expected parts and no diagnostics.

The versioned-signal artifacts were produced from image
`3dshit-test:local` (manifest
`sha256:4a7a50699e43b770282004356458861856205ebae2e19657ba88cd15f39b5ba1`)
with the hardened options in `AGENTS.md` and these in-container commands:

```sh
xvfb-run -a -s "-screen 0 1440x1000x24" \
  ./build/linux/3dshit render examples/versioned-signal.3dshit \
  --output docs/verification/versioned-signal.png
./build/linux/3dshit inspect examples/versioned-signal.3dshit --json \
  > docs/verification/versioned-signal.inspect.json
```

SHA-256 digests:

```text
802ad1036fa8157ce3a8ea5381b066a16846c0ab912e04e15e4e0af47f6e69e8  versioned-signal.png
949eb256a0aae0cf917389820c15bccfadf53f559c920d4ee3dc6a9554f1a12c  versioned-signal.inspect.json
```

The conditional-parade artifacts were produced from image
`3dshit-test:local` (manifest
`sha256:6a2440bad8091562973f468cf524fbd6e575d1afb9cf293bc228935d0a778d7d`)
with the hardened options in `AGENTS.md` and these in-container commands. The
outputs were copied unchanged from the bind-mounted `test-results/` directory
into this directory and verified byte-for-byte.

```sh
xvfb-run -a -s "-screen 0 1440x1000x24" \
  ./build/linux/3dshit render examples/conditional-parade.3dshit \
  --output test-results/conditional-parade.png
./build/linux/3dshit inspect examples/conditional-parade.3dshit --json \
  > test-results/conditional-parade.inspect.json
```

SHA-256 digests:

```text
45d6b23398aa1ef2dc7d2c2bde4e8eafec3ec828c84597096b489bb511823251  conditional-parade.png
c9a6151a3ac61ea09e74bb7b9beb84e04c9c8721f167aa79dacabff8cd2cecdd  conditional-parade.inspect.json
```
