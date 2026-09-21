# Verification artifacts

This directory contains checked-in visual evidence for completed roadmap work.
Each image is captured from the current source with the hardened ARM64 Linux
container and Xvfb workflow documented in `AGENTS.md`.

Current roadmap-slice evidence:

- `primitive-gallery.png` and `primitive-gallery.inspect.json` cover torus,
  capsule, pipe, rounded-box, bounded postfix parameters, local mirroring,
  radial copies, planar grids, and stable names/IDs.
- `component-showcase.png` and `component-showcase.inspect.json` cover
  flattened reusable components and deterministic component expansion.
- `transparency-study.png` and `transparency-study.inspect.json` cover mixed
  opaque, cutout, and alpha-blended parts with per-part opacity.
- `stylized-recipes.png` and `stylized-recipes.inspect.json` cover the
  documented gum, glossy, glass, and fixed-sun recipes. This is also the
  baseline evidence for the separate contact-shadow/AO evaluation.
- `capture-turntable.png`, `capture-turntable.inspect.json`, and
  `capture-turntable/manifest.json` cover scripted camera checkpoints,
  deterministic bounds fitting, bottom anchors, and numbered multi-view
  exports. The three numbered PNGs are the capture-set visual proof;
  `capture-turntable.mp4` is the short temporal proof from the same fixture.

- `constants-staircase.png`: immutable constants driving the staircase layout,
  rotations, and palette in `development/verification/constants-staircase.3dshit`.
- `grouped-robot.png`: nested `robot/body`, `robot/arms`, and `robot/legs`
  groups applied to the six named parts in `development/verification/grouped-robot.3dshit`.
- `grouped-robot.inspect.json`: machine-readable grouping evidence generated from
  the current ARM64 Linux container with
  `./build/linux/3dshit inspect development/verification/grouped-robot.3dshit --json`. It records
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
- `material-lighting.3dshit`, `material-lighting.png`, and
  `material-lighting.inspect.json`: the explicitly
  versioned fixed-camera material example captured under ARM64 Linux/Xvfb. The
  image proves visible per-face shading through the shared forward shader; the
  inspection records the neutral-albedo soft-plastic defaults and empty reserved
  per-part override list.
- `adversarial-showcase.png`: the six-part fixed-orthographic showcase rendered
  from `development/verification/adversarial-showcase.3dshit` under ARM64 Linux/Xvfb. It shows
  the bounded conditional marker sequence, nested group path, and authored
  lighting marker.
- `adversarial-showcase.inspect.json`: the corresponding in-container CLI
  inspection; it records normalized lighting, six parts, representative
  transforms/colors, nested group paths, and no diagnostics.
- `fuzz-seed.png`: the twelve-part fixed-orthographic bounded-control-flow
  fixture rendered from `development/verification/fuzz-seed.3dshit` under ARM64 Linux/Xvfb.
- `fuzz-seed.inspect.json`: the corresponding in-container CLI inspection; it
  records the fixed camera, twelve parts in the `seed-platform` group, and no
  diagnostics.
- `complex-repeat.png`: the 260-part fixed-orthographic repeated-primitive stress
  fixture rendered from `development/verification/complex-repeat.3dshit` under ARM64 Linux/Xvfb.
- `complex-repeat.inspect.json`: the corresponding inspection; it records 256
  cubes in the `repeat-run` group plus the rotated ground and cylinder, cone,
  and sphere markers with no diagnostics.
- `complex-repeat.log`: the capture log proving that each of the six reusable
  primitive meshes was uploaded and unloaded exactly once for the capture.
- `reference-tour.png` and `reference-tour.inspect.json`: the language-reference
  example rendered and inspected under ARM64 Linux/Xvfb. The inspection records
  four parts, the fixed-orthographic camera, normalized lighting, and no
  diagnostics.
- `package-smoke.png` and `package-smoke.inspect.json`: the smoke example
  rendered and inspected from the extracted Linux release archive under ARM64
  Linux/Xvfb. The inspection records three parts and no diagnostics.
- `live-reload-signal.mp4`: four seconds of the real persistent viewport. The
  watched source is atomically edited during capture; the high blue signal
  becomes a lower magenta signal while the same live process remains open.
- `live-reload-signal-final.png` and
  `live-reload-signal-final.inspect.json`: the final rendered frame and model
  inspection from the exact edited source preserved as
  `live-reload-signal-final.3dshit`.
- `live-reload-signal.log`: runtime evidence that generations 1 and 2 were both
  queued and committed by the same live session.
- `deterministic-capture.3dshit`, `deterministic-capture.png`: the five-part
  fixed-camera capture produced twice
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
- `png-output-contract.3dshit`, `png-output-contract.png`, and
  `png-output-contract.inspect.json`: the fixed
  orthographic, three-part PNG output-contract fixture rendered at 640x360 and
  inspected under ARM64 Linux/Xvfb by `scripts/container-test.sh`.
- `reproducible-build.png` and `reproducible-build.inspect.json`: the fixed
  orthographic three-part reproducible-build fixture rendered and inspected
  under ARM64 Linux/Xvfb. The inspection records `partCount: 3` and no
  diagnostics.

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
image: sha256:13f31a4c37fa1f7ef8c5a40e998b97d4bc5d4a6de4ef90bb1af9b1a894ebb131
deterministic-capture.png: 8d245c58598d15e4bbbb57916c056d57de5c470933bd4a85b48272b27dba5288
deterministic-capture.inspect.json: e29d34dbd78862105fd8f240afe29cd46a2e1e97febcdbcf9b4a35b9344a5829
deterministic-capture.log: 47d1220570ee6524c2f3a2a6b397c5b7dd978780979daa2ebfee7eba6ddf3067
deterministic-capture.sha256: 3d9b0d045f3128a68c4625849974a8e12fd350a4f128f7f7cde49caf3ba71e31
run-1 PNG: 8d245c58598d15e4bbbb57916c056d57de5c470933bd4a85b48272b27dba5288
run-2 PNG: 8d245c58598d15e4bbbb57916c056d57de5c470933bd4a85b48272b27dba5288
```

The PNG-options evidence was produced from the same image with the hardened
Xvfb workflow:

```sh
xvfb-run -a -s "-screen 0 1440x1000x24" \
  ./build/linux/3dshit render development/verification/lighting-study.3dshit \
  --output test-results/png-options-transparent.png \
  --width 640 --height 360 --transparent
./build/linux/3dshit inspect development/verification/lighting-study.3dshit --json \
  > test-results/png-options-transparent.inspect.json
```

SHA-256 digests:

```text
51d41dc3a3040ccfc4699d56aa8b68c3cd01ba964c19f9341bc3658ffcf6ac0f  png-options-transparent.png
4f56dd93fb2576c69b95817059d17784c148013b39419b5e011188d9d935c724  png-options-transparent.inspect.json
```

PNG output-contract provenance from the final hardened container capture:

```text
image: sha256:2c59ed6573a1804666bc6603d9c896dd1c3bed8f514f43a8ba63647f70b85a58
png-output-contract.png: e381db5ce883ee7fb0299910a73a5a380d586e38d6652cb76213474b43ef078f
png-output-contract.inspect.json: fd7ff5f345f11501bb447492736ff02035ce244e997923dcd25b93507bda73fe
```

Reproducible-build fixture provenance from the final hardened container run:

```text
image: sha256:e68ed75fe6cd46b0379764edd09397fb9e686adde657b4fdf680988ca6ea64a7
reproducible-build.png: b332a1e86e1444bae754eb9b3a3bb2e4d50570cc90f6c08f1a4693c55a44f949
reproducible-build.inspect.json: 6c074c222c2e6464572fdf4f45c67902519dbd39684496df5d1d8bdb1ad2359e
```

The fixture was generated by `scripts/container-test.sh`, which ran:

```sh
xvfb-run -a -s "-screen 0 1440x1000x24" \
  ./build/linux/3dshit render development/verification/reproducible-build.3dshit \
  --output test-results/reproducible-build.png
./build/linux/3dshit inspect development/verification/reproducible-build.3dshit --json \
  > test-results/reproducible-build.inspect.json
```

The outputs above were copied unchanged from the bind-mounted `test-results/`
directory. The PNG is 1280x720 RGBA8 and the inspection is schema version 1
with fixed orthographic camera metadata, three named parts, and an empty
diagnostics array.

The language-reference tour was produced from image `3dshit-test:local`
(manifest
`sha256:4837acbec42b9db867f1f7732c2927e1fcf06ede4a881c39805652ff63964e32`)
with the hardened options in `AGENTS.md` and these in-container commands:

```sh
xvfb-run -a -s "-screen 0 1440x1000x24" \
  ./build/linux/3dshit render development/verification/reference-tour.3dshit \
  --output test-results/reference-tour.png
./build/linux/3dshit inspect development/verification/reference-tour.3dshit --json \
  > test-results/reference-tour.inspect.json
```

The outputs were copied unchanged from the bind-mounted `test-results/`
directory into this directory. SHA-256 digests:

```text
d62e28e202a25a97d58f29ce436ca0dd1be03289a2c52bed19fc988e4875fe27  reference-tour.png
f6e7b8e3f7dd2702bbb8b0c9aa39a2ea1229262126018911187478cbba664279  reference-tour.inspect.json
```

The release-package smoke artifacts were produced by the rebuilt image
`3dshit-test:local` (manifest
`sha256:34eeb46bf61a57b99b035c859a3cb77230ec6abdbd418ad512f0e208bd91830e`)
with the hardened container workflow. The image built the deterministic
`dist/3dshit-linux.tar.gz`, verified its member allowlist and SHA256SUMS, then
extracted it and ran `bin/3dshit` under Xvfb on `development/verification/package-smoke.3dshit`.
The same run compared Linux package archives built with `TZ=UTC0` and
`TZ=UTC+12` byte-for-byte.

SHA-256 digests:

```text
690813a23ef50e5597e3f924d958f1ec6b48c4d660ad8ea64a19a4ef8c148d5c  package-smoke.png
67ebddc7231651375fdebb19cecffb7ada9280a4ca7229308ba7c52d2bcfd815  package-smoke.inspect.json
```

The versioned-signal artifacts were produced from image
`3dshit-test:local` (manifest
`sha256:13f31a4c37fa1f7ef8c5a40e998b97d4bc5d4a6de4ef90bb1af9b1a894ebb131`)
with the hardened options in `AGENTS.md` and these in-container commands:

```sh
xvfb-run -a -s "-screen 0 1440x1000x24" \
  ./build/linux/3dshit render development/verification/versioned-signal.3dshit \
  --output development/verification/versioned-signal.png
./build/linux/3dshit inspect development/verification/versioned-signal.3dshit --json \
  > development/verification/versioned-signal.inspect.json
```

SHA-256 digests:

```text
93de43bd0b641f655c88fd7e4a98a665cd3c65e21c1862412dd7fec2b4ccfa2e  versioned-signal.png
3628f9dcc67796cb7fd4f79deec62dc4f9966daae88ef9d8dee777d3d78bc07c  versioned-signal.inspect.json
```

The conditional-parade artifacts were produced from image
`3dshit-test:local` (manifest
`sha256:13f31a4c37fa1f7ef8c5a40e998b97d4bc5d4a6de4ef90bb1af9b1a894ebb131`)
with the hardened options in `AGENTS.md` and these in-container commands. The
outputs were copied unchanged from the bind-mounted `test-results/` directory
into this directory and verified byte-for-byte.

The adversarial-showcase artifacts were produced from the rebuilt image
`3dshit-test:local` (manifest
`sha256:13f31a4c37fa1f7ef8c5a40e998b97d4bc5d4a6de4ef90bb1af9b1a894ebb131`)
with the hardened options in `AGENTS.md` and these in-container commands:

```sh
xvfb-run -a -s "-screen 0 1440x1000x24" \
  ./build/linux/3dshit render development/verification/adversarial-showcase.3dshit \
  --output test-results/adversarial-showcase.png
./build/linux/3dshit inspect development/verification/adversarial-showcase.3dshit --json \
  > test-results/adversarial-showcase.inspect.json
```

SHA-256 digests:

```text
6589d087b1263a725696a36ca08818863c4c7fd0c285c91a3f3150623b67a7b3  adversarial-showcase.png
25ce8930c7922af4e29fd914fea7d4faa164d8328cc4ee2f13c1c7dfc418975c  adversarial-showcase.inspect.json
```

The fuzz-seed artifacts were produced from the rebuilt image
`3dshit-test:local` (manifest
`sha256:13f31a4c37fa1f7ef8c5a40e998b97d4bc5d4a6de4ef90bb1af9b1a894ebb131`)
with the hardened options in `AGENTS.md` and these in-container commands:

```sh
xvfb-run -a -s "-screen 0 1440x1000x24" \
  ./build/linux/3dshit render development/verification/fuzz-seed.3dshit \
  --output test-results/fuzz-seed.png
./build/linux/3dshit inspect development/verification/fuzz-seed.3dshit --json \
  > test-results/fuzz-seed.inspect.json
```

The capture was checked for a successful fixed-orthographic evaluation, twelve
parts in `seed-platform`, and an empty diagnostics array. SHA-256 digests:

```text
51daa5bf9430cdd0ea791a6f58a1cbea276ea98d2a72ca765d2173d27c8b8b00  fuzz-seed.png
5c9cd423601e716276e2ac38d07e9ed7dacfbc6f62a8d21f3f639e70c28eb182  fuzz-seed.inspect.json
```

The repeated-primitive artifacts were produced from the rebuilt image
`3dshit-test:local` (manifest
`sha256:13f31a4c37fa1f7ef8c5a40e998b97d4bc5d4a6de4ef90bb1af9b1a894ebb131`)
with the hardened options in `AGENTS.md`:

```sh
xvfb-run -a -s "-screen 0 1440x1000x24" \
  ./build/linux/3dshit render development/verification/complex-repeat.3dshit \
  --output test-results/complex-repeat.png \
  > test-results/complex-repeat.log 2>&1
./build/linux/3dshit inspect development/verification/complex-repeat.3dshit --json \
  > test-results/complex-repeat.inspect.json
```

The inspection records 260 parts and an empty diagnostics array. The renderer
log contains five `primitive mesh upload` and five `primitive mesh unload`
entries, plus `RENDER: primitive mesh cache ready (5 reusable meshes)`; the
custom wedge remains intentionally on the immediate path. SHA-256 digests:

```text
828cc58df586bb99dcff1c81cc19059c891786025b0499e507fd0872f6e5a478  complex-repeat.png
e1e50ee1cdc7374bdcf2c7131ffe1e35f7c2399452d6ab48fe4e4b2b1db1a27e  complex-repeat.inspect.json
d1b53c0ca21b9d15e70e3bb730d885e7b539ad1160e1b2c44808b8764d888b19  complex-repeat.log
```

```sh
xvfb-run -a -s "-screen 0 1440x1000x24" \
  ./build/linux/3dshit render development/verification/conditional-parade.3dshit \
  --output test-results/conditional-parade.png
./build/linux/3dshit inspect development/verification/conditional-parade.3dshit --json \
  > test-results/conditional-parade.inspect.json
```

SHA-256 digests:

```text
c69792442d29011f1b73ef1835005366ecf719b94fd30dff60cab9ae762220f3  conditional-parade.png
3814234c2a374f3792d8170c99fef7b051dfd4871a3ffc6dc72439eec3a0e33d  conditional-parade.inspect.json
```

The live-reload artifacts were produced from image `3dshit-test:local`
(manifest `sha256:13f31a4c37fa1f7ef8c5a40e998b97d4bc5d4a6de4ef90bb1af9b1a894ebb131`)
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
`sha256:13f31a4c37fa1f7ef8c5a40e998b97d4bc5d4a6de4ef90bb1af9b1a894ebb131`).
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
      ./build/linux/3dshit render development/verification/fixed-orthographic-blocks.3dshit \
      --output test-results/fixed-orthographic-blocks.png && \
    xvfb-run -a -s "-screen 0 1440x1000x24" \
      ./build/linux/3dshit render development/verification/fixed-perspective-blocks.3dshit \
      --output test-results/fixed-perspective-blocks.png && \
    ./build/linux/3dshit inspect development/verification/fixed-orthographic-blocks.3dshit \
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
f2366804306a43b41176c7696a626d0a25270764811af84e4faad33ce5b9334c  fixed-orthographic-blocks.png
cafbac71a620d2aef981ff35ce3b819f53b5cd6a53ad84ba539274bd9b6e7b6c  fixed-perspective-blocks.png
bfe6d29925170b500a866070cb3de0ce7314366ecc081c8c7ebf705257d79889  fixed-orthographic-blocks.inspect.json
```
