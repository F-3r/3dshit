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
- `live-reload-signal.mp4`: four seconds of the real persistent viewport. The
  watched source is atomically edited during capture; the high blue signal
  becomes a lower magenta signal while the same live process remains open.
- `live-reload-signal-final.png` and
  `live-reload-signal-final.inspect.json`: the final rendered frame and model
  inspection from the exact edited source preserved as
  `live-reload-signal-final.3dshit`.
- `live-reload-signal.log`: runtime evidence that generations 1 and 2 were both
  queued and committed by the same live session.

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

The live-reload artifacts were produced from image `3dshit-test:local`
(manifest `sha256:786e980780b155487339fcf8fac3c3299bcbd1aef440d22ae5354ce041668bba`)
with the hardened container options in `AGENTS.md`. The single reproducible
command inside that container was:

```sh
./scripts/verify-live-reload.sh test-results
```

That script starts Xvfb and `3dshit live`, starts an H.264 capture, then replaces
the watched temporary source during recording. It subsequently renders and
inspects that exact final source. The bind-mounted outputs were copied unchanged
into this directory and checked byte-for-byte.

SHA-256 digests:

```text
3a82b0137f25a1cad45bda7fce513f51fc8adf8ffadffdb643c6242030879172  live-reload-signal.mp4
b2f539c4f5209d3193db750dc8faece639d0a904617d5c81b57f86cf12e425d9  live-reload-signal-final.png
f65a136b41d9c10191a2f5afb2b64dff3ee35d303479ad78a671bfa0661ec5b1  live-reload-signal-final.inspect.json
e9cabab0eea9cd14c17e425ee9c0be29194e9645430aab7ac46ac9c6078119dc  live-reload-signal-final.3dshit
499e23ff17efd324eba3825968d5ada8cf926619e8d2827ebc55d880f43c1a98  live-reload-signal.log
```
