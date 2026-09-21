# 3dshit

`3dshit` is a tool for creating and exporting low-poly 2D game assets. Its live-coding workflow exists to provide a short feedback loop: edit a small text description, see the result immediately, and refine the asset quickly.

## Live workflow

Start a viewport with a `.3dshit` source file:

```sh
./build/mac/3dshit live examples/hello.3dshit
```

Edit and save the file from any text editor or coding agent. Every observed content or replacement-save change is read and queued immediately, without a debounce timer. Interpretation runs on one background worker so rendering and input remain responsive. If several saves arrive while an evaluation is running, pending work is coalesced and stale completed generations are discarded. The render thread applies only the newest successful model between frames; parse, evaluation, or validation failures appear in the viewport while the last valid model remains visible.

`examples/live-reload-signal.3dshit` is a compact live-reload demonstration.
Change `signal-color` or `signal-height` while its viewport is open to see a new
generation replace the model without interrupting camera input. A newly observed
file-read failure also becomes a generation, so older queued work cannot replace
the last valid model. Generation exhaustion is reported as a fatal internal
ordering error rather than allowing the 64-bit counter to wrap.

The live viewport supports picking with the mouse. A click selects the nearest
part under the cursor and shows its numeric part ID in the status bar and its
primitive, name, group path, transform, color, and hit distance in the
inspection panel. Shift-click selects the innermost group containing the hit
part and highlights all of that group's parts. Clicks that move more than a
small threshold remain camera-orbit gestures; the mouse wheel continues to zoom.
Selection is viewport state and is cleared after a successful source reload.

Inspect a source file without opening the viewport:

```sh
./build/mac/3dshit inspect examples/introspection.3dshit
```

The command prints output produced by `words`, `describe`, and `validate`, followed
by the resulting model's part count. Evaluation diagnostics are written to standard
error and produce a nonzero exit status.

Use `--json` for a stable, machine-readable result containing introspection output,
the complete evaluated model, and structured diagnostics:

```sh
./build/mac/3dshit inspect examples/introspection.3dshit --json
```

The top-level object has `schemaVersion`, `languageVersion`, `ok`, `output`,
`warnings`, `dependencies`, `cameraMode`, `lighting`, `material`, `model`, and
`diagnostics` fields. `model`,
`cameraMode`, `lighting`, and `material` are `null` after a failed atomic evaluation.
`languageVersion` is `null` only when tokenization or language selection fails;
once a compatible version is selected, later evaluation failures retain it.

## Language version

New scripts should declare the language version as their first two tokens (comments
and whitespace may precede it):

```forth
3dshit 1
cube add
```

Version 1 declarations are accepted. Numeric spellings `1`, `1.0`, `+1`, and
`01` intentionally select the same integer version. Negative, fractional, zero,
unsupported, overflowing, and word-valued versions are rejected. An unsupported,
malformed, or misplaced declaration fails with a source-located diagnostic before
the model is changed. The `3dshit` word is reserved: it cannot name a definition or
constant, and it is rejected inside definitions and repetition blocks even when
those bodies would never execute.

Declarations remain optional so existing unversioned scripts continue to run as
version 1. Blank space and `\`, `#`, or `//` line comments may precede an explicit
declaration. `inspect` prints the selected language version, and `inspect --json`
reports it separately from the JSON `schemaVersion`.

`examples/versioned-signal.3dshit` is a visibly rendered, explicitly versioned
example.

The initial language supports low-poly `cube`, `wedge`, `cylinder`, `cone`, `sphere`, `plane`, `torus`, `capsule`, `pipe`, and `rounded-box` primitives, followed by bounded postfix modifiers and `add`:

```forth
begin
cube "body" name 0 0.5 0 position 2 1 3 scale "#d97706" color add
commit
```

Rotation is expressed in degrees. Colors may be `"#RRGGBB"`, `"#RRGGBBAA"`, or numeric RGB channels in the range 0 through 1.

Source files can include project-relative component libraries with
`import "components/library.3dshit"`. Imports are include-once, share the same
evaluation state, and are watched alongside the root file during `live`; failed
dependency reloads preserve the last valid model. Hex colors can be derived
with `mix`, `lighten`, and `darken`, whose finite amounts clamp to `[0,1]`.
See [`docs/palette-recoloring.md`](docs/palette-recoloring.md) and
[`examples/palette-recoloring.3dshit`](examples/palette-recoloring.3dshit).

## Language reference

The formal, versioned language and command-line contract is maintained in
[`docs/language-reference.md`](docs/language-reference.md). The short summary
below is kept as a quick-start overview; the standalone reference is the
authoritative list of grammar, limits, JSON fields, options, and exit statuses.

Stack effects use `--` to separate inputs from outputs. A `part` is an unfinished primitive; `add` is the only word that commits it to the model.

| Word | Stack effect | Meaning |
| --- | --- | --- |
| `cube`, `wedge`, `cylinder`, `cone`, `sphere`, `plane` | `( -- part )` | Create an unfinished primitive. |
| `name` | `( part string -- part )` | Set the part name. |
| `position` | `( part x y z -- part )` | Set translation in model units. |
| `rotation` | `( part x y z -- part )` | Set Euler rotation in degrees. |
| `scale` | `( part x y z -- part )` | Set scale along each local axis. |
| `pivot` | `( part x y z -- part )` | Set the local point around which rotation and scale occur. |
| `color` | `( part string -- part )` or `( part r g b -- part )` | Set flat color from hexadecimal text or normalized channels. |
| `mix` | `( color color amount -- color )` | Mix hexadecimal colors with amount clamped to `[0,1]`. |
| `lighten`, `darken` | `( color amount -- color )` | Derive bounded lighter/darker hexadecimal colors. |
| `dup` | `( value -- value value )` | Duplicate the top value; copied unfinished parts can be modified independently. |
| `+` | `( a b -- sum )` | Add two numbers. |
| `-` | `( a b -- difference )` | Subtract `b` from `a`. |
| `*` | `( a b -- product )` | Multiply two numbers. |
| `/` | `( a b -- quotient )` | Divide `a` by `b`; division by zero is an error. |
| `times` ... `end` | `( count -- )` | Repeat the enclosed block `count` times. |
| `i` | `( -- index )` | Push the zero-based index of the innermost active loop. |
| `if` ... `else` ... `then` | `( condition -- )` | Execute the first branch when a number is non-zero, otherwise execute the optional `else` branch. |
| `add` | `( part -- )` | Validate and append the part to the candidate model. |
| `begin`, `commit` | `( -- )` | Optional transaction markers; the stack must be empty. |
| `words` | `( -- )` | Emit the built-in words in registry order, followed by user-defined words in lexical order. |
| `describe` | `( string -- )` | Emit the stack effect and description of a built-in, or identify a user-defined word. |
| `validate` | `( -- )` | Validate parts added so far and emit a deterministic summary. |
| `constant` | `( value -- )` | Bind or update a number or string for the following word name during this evaluation. |
| `group` | `( string -- )` | Begin a named group; subsequently added parts record its nested group path. |
| `end-group` | `( -- )` | End the innermost active group. |
| `camera-perspective` | `( -- )` | Select the default mouse-orbit perspective viewport. |
| `camera-orthographic` | `( -- )` | Select a mouse-orbit orthographic viewport. |
| `camera-fixed-perspective` | `( -- )` | Select a perspective viewport whose current pose cannot be moved. |
| `camera-fixed-orthographic` | `( -- )` | Select an orthographic viewport whose current pose cannot be moved. |
| `light-direction` | `( x y z -- )` | Set the normalized sun direction toward the model; zero vectors are rejected. |
| `light-intensity` | `( intensity -- )` | Set sun intensity in the bounded range 0 through 1. |
| `sides`, `rings`, `segments`, `top-radius`, `major-radius`, `tube-radius`, `corner-radius`, `bevel-segments` | `( part value -- part )` | Set bounded generated-geometry parameters. |
| `mirror-x`, `mirror-y`, `mirror-z` | `( part -- part )` | Mirror a part across a local axis. |
| `radial-add`, `planar-add` | `( part ... -- )` | Add deterministic radial copies or an X/Z grid. |
| `opacity`, `opaque`, `cutout`, `alpha-blend` | `( part value -- part )` or `( part -- part )` | Set per-part transparency metadata. |

Camera words set evaluation metadata rather than model data: `ModelDocument`
contains no camera. The last executed camera word wins, and a file without one
uses `camera-perspective`. A successful live reload preserves the current pose;
switching projection uses that projection's default framing (45-degree
perspective or an orthographic view size of 10). A failed reload preserves the
last valid model and camera mode.
`examples/fixed-orthographic-blocks.3dshit` demonstrates the fixed orthographic
mode.

Scripted capture metadata is available through `camera-position`, `camera-target`,
`camera-up`, `camera-fov`, `camera-zoom`, `camera-orbit`, `capture`, `frame-fit`,
`anchor-center`, `anchor-bottom`, `anchor-custom`, and `frame-padding`. Render
checkpoints with `--captures-dir DIR`; the command writes numbered PNGs and a
manifest. See `examples/capture-turntable.3dshit` and
`docs/verification/capture-turntable/manifest.json`.

Lighting words set renderer metadata rather than model data: `ModelDocument`
contains no light or raylib types. The direction points from a surface toward
the sun and is normalized during evaluation. The renderer uses one shared
forward shader for live preview and PNG capture; it transforms each mesh normal
with the draw transform, applies directional diffuse and soft-plastic specular
response, and shows the sun direction as a viewport marker. Files without
lighting words use the exactly normalized overhead direction and full intensity.
A failed reload preserves the last valid lighting settings. See
`examples/lighting-study.3dshit` for a compact lighting example and
`examples/material-lighting.3dshit` for face shading across cubes, a wedge, and
a sphere.

Material metadata is renderer-independent. Every document carries a global
default of non-metallic, moderately rough, low-specular soft plastic, while each
part has a reserved optional material override slot for future DSL words. The
current language leaves those override slots empty. JSON inspection reports the
default and any populated overrides; no external material or texture file is
needed for PNG output because the renderer supplies a neutral built-in 1x1
albedo.

Transform order is translation, pivot translation, Z/Y/X rotation, scale, then inverse pivot translation. A zero pivot preserves the original behavior. For example, `cube 0 -0.5 0 pivot 0 0 45 rotation add` rotates a unit cube around the center of its bottom face.

Avoid negative scale values when mirroring rendered primitives. A negative scale
reverses triangle winding, so back-face culling can make outward surfaces disappear.
Prefer an equivalent rotation when the primitive is symmetric on the other flipped
axis. For example, the mirrored roof wedge in `examples/hello.3dshit` uses a
180-degree Y rotation and positive scale.

Define a reusable word with `: name ... ;`. Definitions are local to one complete-file evaluation, may refer to definitions declared later in the file, and cannot replace built-ins. Nested definitions are rejected. For example:

```forth
: red-cube cube "#ef4444" color ;
red-cube 0 1 0 position add
```

Execution is bounded by instruction-count and call-depth limits, including recursive user words.
Arithmetic rejects non-numeric operands, division by zero, and non-finite results.
Repetition counts must be non-negative integers within the configured limit. Loops
may be nested, and `i` refers to the innermost loop:

```forth
8 times
  cube i 0.6 * 0 0 position add
end
```

Conditionals consume a numeric condition: zero is false and any non-zero number
is true. `else` is optional, conditionals may nest, and they work inside user
definitions and repetition blocks. Conditional markers are checked throughout
the complete file before execution, including skipped branches, while words in
an unselected branch are not executed. Mixed conditional and repetition nesting
is bounded by the configured control-depth limit:

```forth
i if
  cube
else
  sphere
then
add
```

Introspection output is returned separately from diagnostics, so it does not affect
the value stack. For example, `words`, `"cube" describe`, and `validate` can be
used inside an evaluation without changing the resulting model. `describe` rejects
unknown names, and `validate` fails the complete evaluation if the candidate model
is invalid.

Define numeric or string values with conventional Forth syntax. Constants are scoped
to one complete-file evaluation and cannot replace built-ins or user words. Repeat
the binding when a reusable component should read a new value on its next invocation:

```forth
0.6 constant spacing
"#38bdf8" constant paint
cube spacing 0 0 position paint color add

"#f97316" constant paint
cube spacing 1 0 position paint color add
```

`examples/spiral-tower.3dshit` demonstrates repeated construction with `dup`: one unfinished cube remains on the stack as a template while independently transformed copies are added as successive tower levels.

`examples/arithmetic-garden.3dshit` uses all four arithmetic words to derive the
positions, scales, and rotations of a small symmetrical monument.

`examples/repetition-staircase.3dshit` combines `times`, `i`, and arithmetic to
generate a rising sequence from a compact source file.

`examples/constants-staircase.3dshit` gives the repeated layout and palette
readable names, so changing a single constant reshapes or recolors the model.

`examples/conditional-parade.3dshit` uses nested conditionals inside repetition
to select a sphere leader, cone guide, and cube column from the loop index.

`examples/complex-repeat.3dshit` is a bounded renderer stress fixture: it
evaluates 256 grouped cubes plus a rotated ground plane and cylinder, cone, and
sphere markers. The viewport uploads each of the six cached raylib primitive
meshes once per session and reuses that geometry with per-part transforms,
pivots, scales, colors, and the shared forward shader. The ARM64/Xvfb container
test checks the 260-part inspection and exact six-upload, six-unload cache log
alongside its PNG.

Group related parts with `"name" group ... end-group`. Groups may nest up to the
configured group-depth limit. Each part records the active outer-to-inner group
path when `add` commits it; grouping does not change transforms or rendering.
Unmatched markers and empty names fail the complete evaluation atomically. See
`examples/grouped-robot.3dshit` for a model organized into body and limb groups.
`examples/4x4-suv.3dshit` is a compact low-poly off-road SUV assembled from
primitive body panels, glass, roof rails, lights, hubs, and four driven wheels.

## Bounded adversarial inputs

The interpreter rejects malformed or hostile input deterministically before it
can replace the last valid model. Source bytes, tokenization, stack growth, strings,
instructions, recursive calls, repetition, groups, conditionals, and model
parts each have explicit bounds; malformed nesting, invalid declarations,
unsupported escapes, out-of-range numbers, and unknown words produce one
source-located diagnostic. The complete failure leaves the caller's document
unchanged, including when a private candidate had already built parts.

Live evaluation is cooperatively cancellable. `EvaluationWorker` requests
cancellation from the active `Interpreter` evaluation when a newer source is
submitted, a watched file becomes invalid, or the worker shuts down. The
interpreter checks the shared `CancellationToken` during tokenization,
preflight, control-flow execution, and before the atomic model swap; a
cancelled evaluation produces a diagnostic and never replaces the last valid
model. Existing two-argument custom evaluator callbacks remain supported, while
agent integrations that need cancellation can use the three-argument
`EvaluateWithCancellation` callback.

Run the focused suite with `make test-adversarial`. It has a portable
five-second process timeout on macOS and Linux and reads the representative
fixtures under `tests/fixtures/adversarial/`; this target itself runs the core
test only. The valid `examples/adversarial-showcase.3dshit` fixture exercises
the same bounded control flow and is rendered by the ARM64/Xvfb container
workflow.

Run `make test-fuzz` for the deterministic bounded property harness. It uses
the fixed seed `0x3d5eed5eed5eed5e`, generates 2,048 sources of at most 1,024
bytes, and keeps interpreter limits below the production defaults. Its fixed
boundary corpus also drives token, string, part, instruction, repetition,
loop-depth, control-depth, and group-depth limits, including comments and
`group`/`end-group` syntax. Each candidate starts from a valid seed model;
failed evaluations must leave that model unchanged, while successful candidates
must still pass model validation. The existing five-second process timeout also
makes a tokenizer or interpreter hang fail the test portably.
`examples/fuzz-seed.3dshit` is a valid, bounded control-flow fixture used for
the accompanying Xvfb render and inspection artifact.

## Source and vendored dependency layout

The build expects application sources in `src/*.cpp`, public headers in `include/`, and core test sources in `tests/core/*.cpp`. It expects a complete, pinned raylib source release at `vendor/raylib`; in particular, `vendor/raylib/src/raylib.h` and raylib's C source files must be present. Commit that directory to the repository together with the upstream version, license, source URL, and checksum. Normal `make` and container test runs neither download nor update raylib.

The authoritative provenance, license status, offline build, deterministic
packaging, and hardened ARM64/Xvfb verification procedure is in
[`docs/reproducible-build.md`](docs/reproducible-build.md).

## Native macOS build

Install Apple's Command Line Tools, then run:

```sh
make mac
./build/mac/3dshit live examples/hello.3dshit
```

The target uses Apple Clang through `xcrun`, compiles as C++20, and links the Cocoa, CoreVideo, IOKit, GLUT, and OpenGL system frameworks. It does not require Homebrew.

## Release packages

The release targets package an already-built platform binary together with all
canonical `.3dshit` examples, the language reference, the README,
`DEPENDENCIES.md`, and the vendored raylib zlib/libpng license notice at
`docs/licenses/raylib-LICENSE`. Archives contain no project license because this
repository does not declare one:

```sh
make package-mac
make package-linux
```

`package-mac` runs on macOS and packages `build/mac/3dshit` into
`dist/3dshit-mac.tar.gz`; `package-linux` runs in the Linux build environment
and packages `build/linux/3dshit` into `dist/3dshit-linux.tar.gz`. The script
can also be called directly with the platform and output path:

```sh
scripts/package-release.sh mac dist/3dshit-mac.tar.gz
scripts/package-release.sh linux dist/3dshit-linux.tar.gz
```

Both
archives are deterministic for the same inputs and do not download anything.
The Linux archive can be verified in the pinned ARM64 container; the verifier
extracts it, renders the included smoke example under Xvfb, and checks the
non-empty PNG and JSON inspection result:

```sh
./scripts/verify-release-package.sh dist/3dshit-linux.tar.gz
```

The verifier must run as Linux ARM64 with `xvfb-run` available. The hardened
container workflow runs it from the built image with:

```sh
docker run --rm --platform linux/arm64 --network=none \
  --cap-drop=ALL --security-opt=no-new-privileges --read-only \
  --tmpfs /tmp:rw,noexec,nosuid,size=256m \
  --mount type=bind,src="$(pwd)/test-results",dst=/workspace/test-results \
  3dshit-test:local sh -lc 'RELEASE_VERIFY_WORKDIR=test-results \
    ./scripts/verify-release-package.sh \
  dist/3dshit-linux.tar.gz
  '
```

## Linux ARM64 container

The Dockerfile targets Linux ARM64 and contains Clang, Make, X11/Mesa development libraries, and Xvfb. Package installation happens only while creating the toolchain image; the project build itself uses the checked-in raylib tree. The final test stage runs as the unprivileged `runner` user (UID/GID 10001).

Build the dependency-bearing toolchain when it needs refreshing. This is the only container step that requires network access:

```sh
docker buildx build --platform linux/arm64 \
  -f Dockerfile.toolchain \
  -t 3dshit-toolchain:local --load .
```

The application image is separate from the toolchain image, so project builds never execute `apt` and can be forced offline even when source or build files change:

```sh
docker buildx build --platform linux/arm64 \
  --network=none \
  -t 3dshit-test:local --load .
```

Run the headless test with no network, no Linux capabilities, no privilege escalation, a read-only root filesystem, and a writable artifact mount:

```sh
mkdir -p test-results
docker run --rm \
  --platform linux/arm64 \
  --network=none \
  --cap-drop=ALL \
  --security-opt=no-new-privileges \
  --read-only \
  --tmpfs /tmp:rw,noexec,nosuid,size=256m \
  --mount type=bind,src="$(pwd)/test-results",dst=/workspace/test-results \
  3dshit-test:local
```

The smoke test runs core tests, renders `examples/hello.3dshit` under Xvfb, and writes `test-results/hello.png` on the host. The image's default command is `scripts/container-test.sh`.

`render` reads and evaluates one immutable source snapshot before graphics are
initialized, ignores live input and file changes, renders exactly two frames
from a fixed pose, and exports the second frame. Output is PNG-only: the path
must end in lowercase `.png`, its parent directory must already exist, and an
existing file is overwritten. Read, evaluation, screen-capture, and export
failures return nonzero.

The capture size defaults to 1280x720. `--width PIXELS` and `--height PIXELS`
accept dimensions from 16 through 4096; invalid values fail before a window is
created. Use `--transparent` to omit the preview grid, axes, sun marker, and
overlay while preserving the model's alpha in the PNG background. For example:

```sh
3dshit render examples/lighting-study.3dshit \
  --output preview.png --width 1024 --height 768 --transparent
```

PNG preview export is the supported output contract. Model interchange exports
(including OBJ and GLB/glTF), export-scale and coordinate-system controls, and
validation in independent model viewers are intentionally out of scope until a
model-export format is adopted. `examples/png-output-contract.3dshit` is the
small checked-in fixture for the fixed-camera PNG render contract; the container
test renders it at 640x360 and verifies its three-part inspection.

The compatibility form `3dshit --once FILE --screenshot OUTPUT.png` accepts
the same `--width`, `--height`, and `--transparent` options. Both forms render
into an RGBA target before export, so transparent captures contain zero-alpha
background pixels while the model remains visible.

`make test-deterministic-capture` is intended for the pinned ARM64 Linux image,
not as host-platform enforcement. There it forces Mesa software rendering under
Xvfb and proves that two 1280x720 RGBA captures are byte-identical, opaque,
timestamp-free, and safely overwrite an existing file. Byte identity outside
that pinned container/driver stack is not guaranteed.

The toolchain image also includes FFmpeg for short Xvfb recordings. After
mounting a writable `test-results/` directory, run:

```sh
./scripts/record-video.sh examples/spiral-tower.3dshit \
  test-results/spiral-tower.mp4 3
```

The recorder writes a silent 1280x720 H.264 MP4 at 30 fps. See `AGENTS.md`
for the complete hardened container command.

## Make targets

- `make mac` builds `build/mac/3dshit` with Apple Clang and macOS frameworks.
- `make linux` builds `build/linux/3dshit` with Clang and X11/OpenGL libraries.
- `make test-core` builds and runs the platform-independent C++ core tests natively on macOS or Linux, without linking raylib.
- `make test-fuzz` runs the fixed-seed bounded tokenizer/interpreter property harness with a five-second timeout.
- `make test-adversarial` checks bounded adversarial scripts; the container test renders the showcase and repeated-primitive fixtures under Xvfb.
- `make test-headless` builds and renders the example under Xvfb on Linux.
- `make test-deterministic-capture` verifies the capture fixture and PNG structure; run it in the pinned ARM64 Linux container.
- `make package-mac` and `make package-linux` create deterministic platform archives in `dist/`; `scripts/verify-release-package.sh` verifies the Linux archive under ARM64/Xvfb.
- `make clean` removes `build/` and `test-results/`.

For a direct in-container invocation, `make test-headless` and `./scripts/container-test.sh` use the same Xvfb display geometry and artifact path.
