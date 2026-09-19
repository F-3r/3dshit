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
- `lighting-study.png`: the fixed-camera lighting example captured under the
  ARM64 Linux/Xvfb workflow, including the authored sun-direction marker and
  the deterministic per-part tint preview.
- `lighting-study.inspect.json`: the corresponding in-container CLI inspection;
  it records the normalized lighting direction, intensity, seven parts, and no
  diagnostics.
- `adversarial-showcase.png`: the six-part fixed-orthographic showcase rendered
  from `examples/adversarial-showcase.3dshit` under ARM64 Linux/Xvfb. It shows
  the bounded conditional marker sequence, nested group path, and authored
  lighting marker.
- `adversarial-showcase.inspect.json`: the corresponding in-container CLI
  inspection; it records normalized lighting, six parts, representative
  transforms/colors, nested group paths, and no diagnostics.
- `fuzz-seed.png`: the twelve-part fixed-orthographic bounded-control-flow
  fixture rendered from `examples/fuzz-seed.3dshit` under ARM64 Linux/Xvfb.
- `fuzz-seed.inspect.json`: the corresponding in-container CLI inspection; it
  records the fixed camera, twelve parts in the `seed-platform` group, and no
  diagnostics.
- `live-reload-signal.mp4`: four seconds of the real persistent viewport. The
  watched source is atomically edited during capture; the high blue signal
  becomes a lower magenta signal while the same live process remains open.
- `live-reload-signal-final.png` and
  `live-reload-signal-final.inspect.json`: the final rendered frame and model
  inspection from the exact edited source preserved as
  `live-reload-signal-final.3dshit`.
- `live-reload-signal.log`: runtime evidence that generations 1 and 2 were both
  queued and committed by the same live session.
- `deterministic-capture.png`: the five-part fixed-camera capture produced twice
  with byte-identical results and an opaque RGBA channel.
- `deterministic-capture.inspect.json`: semantic evidence for the fixed camera,
  default overhead lighting, five named parts, their transforms/colors, and
  empty diagnostics.
- `deterministic-capture.log`: the second capture's graphics/software-renderer
  report and exact ordered two-frame/export trace.
- `deterministic-capture.sha256`: hashes for the PNG, inspection, and both
  independently rendered PNG runs.
- `png-options-transparent.png`: the seven-part lighting example rendered at
  640x360 with `--transparent`; its alpha channel contains both zero-alpha
  background pixels and nonzero model pixels.
- `png-options-transparent.inspect.json`: the corresponding in-container
  inspection of the seven-part lighting example.

## Deterministic one-shot capture

These artifacts are generated only inside the pinned ARM64 Linux image. The
verifier forces `LIBGL_ALWAYS_SOFTWARE=1`, requires the reported renderer to be
llvmpipe/softpipe, and runs Xvfb at 1440x1000x24. It proves two-run byte
identity, successful overwrite, exact frame order, pre-graphics source
failures, a nonzero export failure, and this PNG contract: 1280x720, 8-bit RGBA
(color type 6), alpha uniformly 255 after decoding, only `IHDR`/`IDAT`/`IEND`
chunks, and therefore no `tIME` metadata. Byte identity outside this pinned
software stack is not guaranteed.

The image is rebuilt and the artifacts are produced with the hardened workflow:

```sh
docker buildx build --platform linux/arm64 --network=none \
  -t 3dshit-test:local --load .
docker image inspect 3dshit-test:local --format '{{.Id}}'
mkdir -p test-results && chmod ugo+rwx test-results
docker run --rm --platform linux/arm64 --network=none --cap-drop=ALL \
  --security-opt=no-new-privileges --read-only \
  --tmpfs /tmp:rw,noexec,nosuid,size=256m \
  --mount type=bind,src="$(pwd)/test-results",dst=/workspace/test-results \
  3dshit-test:local \
  ./scripts/verify-deterministic-capture.sh ./build/linux/3dshit test-results
```

The generated files are copied unchanged from `test-results/` into this
directory. The exact image manifest and artifact hashes are recorded below.

Final deterministic-capture provenance:

```text
image: sha256:f7460374501928f3c7d1831c3761247c41369891ab1166587fe287af1f9813e2
deterministic-capture.png: 2c118a0f1d02628dc32efb1fb891d9409a747f79c88b3177a401e7d9e285df90
deterministic-capture.inspect.json: e29d34dbd78862105fd8f240afe29cd46a2e1e97febcdbcf9b4a35b9344a5829
deterministic-capture.log: a1ff905334e6008da8c1204c6535832f98c3d74973c935571a32ec20b22fad64
deterministic-capture.sha256: 39b78c6d4efee7174535d061d47e5dd69a82232b5ab6d552c7c3f79dca08ccc5
run-1 PNG: 2c118a0f1d02628dc32efb1fb891d9409a747f79c88b3177a401e7d9e285df90
run-2 PNG: 2c118a0f1d02628dc32efb1fb891d9409a747f79c88b3177a401e7d9e285df90
```

The PNG-options evidence was produced from the same image with the hardened
Xvfb workflow:

```sh
xvfb-run -a -s "-screen 0 1440x1000x24" \
  ./build/linux/3dshit render examples/lighting-study.3dshit \
  --output test-results/png-options-transparent.png \
  --width 640 --height 360 --transparent
./build/linux/3dshit inspect examples/lighting-study.3dshit --json \
  > test-results/png-options-transparent.inspect.json
```

SHA-256 digests:

```text
51d41dc3a3040ccfc4699d56aa8b68c3cd01ba964c19f9341bc3658ffcf6ac0f  png-options-transparent.png
4f56dd93fb2576c69b95817059d17784c148013b39419b5e011188d9d935c724  png-options-transparent.inspect.json
```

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

The adversarial-showcase artifacts were produced from the rebuilt image
`3dshit-test:local` (manifest
`sha256:d5970dc3a9d80fea40b8d3978f8cf1ff016911a424e8d78446f51a623f87cf52`)
with the hardened options in `AGENTS.md` and these in-container commands:

```sh
xvfb-run -a -s "-screen 0 1440x1000x24" \
  ./build/linux/3dshit render examples/adversarial-showcase.3dshit \
  --output test-results/adversarial-showcase.png
./build/linux/3dshit inspect examples/adversarial-showcase.3dshit --json \
  > test-results/adversarial-showcase.inspect.json
```

SHA-256 digests:

```text
6589d087b1263a725696a36ca08818863c4c7fd0c285c91a3f3150623b67a7b3  adversarial-showcase.png
25ce8930c7922af4e29fd914fea7d4faa164d8328cc4ee2f13c1c7dfc418975c  adversarial-showcase.inspect.json
```

The fuzz-seed artifacts were produced from the rebuilt image
`3dshit-test:local` (manifest
`sha256:c1f8e608cce820760de13d3417116f20e79885e1ae0f158b5b7dc1adc22478c5`)
with the hardened options in `AGENTS.md` and these in-container commands:

```sh
xvfb-run -a -s "-screen 0 1440x1000x24" \
  ./build/linux/3dshit render examples/fuzz-seed.3dshit \
  --output test-results/fuzz-seed.png
./build/linux/3dshit inspect examples/fuzz-seed.3dshit --json \
  > test-results/fuzz-seed.inspect.json
```

The capture was checked for a successful fixed-orthographic evaluation, twelve
parts in `seed-platform`, and an empty diagnostics array. SHA-256 digests:

```text
6c0959800c55eec587d0e7b0ab95aca5f8043c2aa1e760e57f63590e92dcccb2  fuzz-seed.png
5c9cd423601e716276e2ac38d07e9ed7dacfbc6f62a8d21f3f639e70c28eb182  fuzz-seed.inspect.json
```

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

## Fixed and orthographic camera modes

`fixed-orthographic-blocks.png` and `fixed-perspective-blocks.png` render the
same 13-part geometry from the same fixed pose. Their parallel and perspective
projections are visibly distinct. `fixed-orthographic-blocks.inspect.json`
records `cameraMode: "fixed-orthographic"`, 13 parts, and no diagnostics.

The container contains neither `xdotool` nor `ydotool`, so synthetic pointer
input was not added to this evidence. Instead, deterministic core tests cover
the exact renderer decisions: orbit versus fixed mobility, perspective versus
orthographic projection, projection defaults, the orthographic zoom clamp from
1 through 250, and the 1280x720 viewport's 16:9 aspect ratio. The paired Xvfb
captures exercise the renderer itself.

The artifacts were produced from `3dshit-test:local` (manifest
`sha256:7b11086276b3cc8deed2366869cfc5d1ac8caec3250d5b5ed84814d6f2ce32ef`).
The image was rebuilt from the current source and tested with:

```sh
docker buildx build --platform linux/arm64 \
  --network=none \
  -t 3dshit-test:local --load .

mkdir -p test-results
chmod ugo+rwx test-results

docker run --rm \
  --platform linux/arm64 \
  --network=none \
  --cap-drop=ALL \
  --security-opt=no-new-privileges \
  --read-only \
  --tmpfs /tmp:rw,noexec,nosuid,size=256m \
  --mount type=bind,src="$(pwd)/test-results",dst=/workspace/test-results \
  3dshit-test:local \
  sh -lc 'make test-headless && \
    xvfb-run -a -s "-screen 0 1440x1000x24" \
      ./build/linux/3dshit render examples/fixed-orthographic-blocks.3dshit \
      --output test-results/fixed-orthographic-blocks.png && \
    xvfb-run -a -s "-screen 0 1440x1000x24" \
      ./build/linux/3dshit render examples/fixed-perspective-blocks.3dshit \
      --output test-results/fixed-perspective-blocks.png && \
    ./build/linux/3dshit inspect examples/fixed-orthographic-blocks.3dshit \
      --json > test-results/fixed-orthographic-blocks.inspect.json && \
    test -s test-results/fixed-orthographic-blocks.png && \
    test -s test-results/fixed-perspective-blocks.png'

grep -F '"cameraMode":"fixed-orthographic"' \
  test-results/fixed-orthographic-blocks.inspect.json >/dev/null
grep -F '"partCount":13' \
  test-results/fixed-orthographic-blocks.inspect.json >/dev/null
```

The generated files were copied unchanged into this directory. SHA-256
digests:

```text
1b9e5e4ef3f155bc2c200dd5a84033db2fdf2a9691ca81888819a4f9ae66976c  fixed-orthographic-blocks.png
dca33e02e77cd661f55771080d8c788eabb34f03d4175cccfa5cf81535e9f2a8  fixed-perspective-blocks.png
e3bbfe702233010dd5b7aeb9ae553b5646a589de309289f9e25869eb50d4af64  fixed-orthographic-blocks.inspect.json
```
