# Project guidance

## Purpose

3dshit is a C++20, raylib-based low-poly live-coding environment. Each
`.3dshit` file describes one model asset using a small Forth-like language.

Preserve these constraints:

- No package manager or network access during normal builds.
- Keep raylib vendored under `vendor/raylib`.
- Keep the model layer independent of raylib types.
- Treat complete-file evaluation as an atomic transaction.
- Preserve the last valid model when evaluation fails.
- Keep the language deterministic, bounded, and safe for generated input.

## Current state

The implementation is ahead of `ROADMAP.md`. Already implemented:

- Model document, primitives, validation, and stable part IDs.
- Tokenization, built-in and per-evaluation user word registries, and stack-based interpretation.
- Primitive, position, rotation, scale, pivot, color, naming, `dup`, `begin`, `commit`, and `add` words.
- Interpreter token, stack, model, string, instruction, and call-depth limits with structured diagnostics.
- File watching for in-place and replacement writes.
- Live rendering, atomic reloads, error display, and PNG rendering.
- macOS and Linux/container build paths.
- Core interpreter and watcher tests.

Inspect the code before relying on roadmap checkboxes.

## Resume checklist

Run these first:

```sh
git status --short --branch
make mac
```

Then run the renderer checks in the Linux container as required below.

## **MANDATORY: renderer tests and captures use Linux/Xvfb**

**Always run automated testing and artifact capture in the ARM64 Linux
container. Any renderer test, PNG screenshot capture, or MP4 recording must run
under Xvfb inside that container. Never launch the native macOS renderer for
testing or artifact capture.** The native macOS target may be compiled with
`make mac`, but it is only for a human-run interactive preview.

This rule applies even when working on macOS and even when a native binary is
already available. Rebuild `3dshit-test:local` from the current source, run it
with the hardened container options documented below, and verify the resulting
artifact from `test-results/`.

For the standard renderer test, invoke `make test-headless` **inside the ARM64
Linux container**. Running this target directly on a host Linux installation
does not satisfy the project test policy:

```sh
make test-headless
```

## Linux/Xvfb screenshots

**The ARM64 Linux container is the only supported environment for automated
screenshots.** Rebuild the application image offline so it contains the current
source:

```sh
docker buildx build --platform linux/arm64 \
  --network=none \
  -t 3dshit-test:local --load .
```

Prepare the ignored artifact directory. The container runs as UID/GID 10001,
so the bind-mounted directory must be writable by that user:

```sh
mkdir -p test-results
chmod ugo+rwx test-results
```

Render any example under Xvfb:

```sh
docker run --rm \
  --platform linux/arm64 \
  --network=none \
  --cap-drop=ALL \
  --security-opt=no-new-privileges \
  --read-only \
  --tmpfs /tmp:rw,noexec,nosuid,size=256m \
  --mount type=bind,src="$(pwd)/test-results",dst=/workspace/test-results \
  3dshit-test:local \
  sh -lc 'xvfb-run -a -s "-screen 0 1440x1000x24" \
    ./build/linux/3dshit render docs/examples/basics/spiral-tower.3dshit \
    --output test-results/spiral-tower.png'

test -s test-results/spiral-tower.png
```

Keep the `--output` path relative to `/workspace`, as shown. Absolute output
paths may not be written reliably by raylib. Captures under `test-results/`
are ignored by default; add one explicitly with `git add -f` only when it is
intended to be a checked-in artifact.

### Short MP4 recordings

FFmpeg is installed only in `3dshit-toolchain:local`, where development tools
belong. After changing `Dockerfile.toolchain`, refresh that image with network
access, then rebuild the application image offline:

```sh
docker buildx build --platform linux/arm64 \
  -f Dockerfile.toolchain \
  -t 3dshit-toolchain:local --load .

docker buildx build --platform linux/arm64 \
  --network=none \
  -t 3dshit-test:local --load .
```

Record a three-second, 1280x720, 30 fps H.264 MP4 from Xvfb:

```sh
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
  ./scripts/record-video.sh \
    docs/examples/basics/spiral-tower.3dshit \
    test-results/spiral-tower.mp4 \
    3

test -s test-results/spiral-tower.mp4
```

The recorder captures video only; it does not request microphone or system
audio access. MP4 files under `test-results/` remain ignored unless explicitly
added with `git add -f`.

Do not discard or overwrite uncommitted work. The repository may initially
contain a fully untracked implementation.

## Project layout

- `include/3dshit/`: public C++ interfaces
- `src/`: implementation and CLI
- `tests/`: core tests
- `docs/examples/`: user-facing `.3dshit` models used by the documentation
- `development/verification/`: development fixtures and their verification artifacts
- `vendor/raylib/`: pinned dependency
- `scripts/`: container/test helpers
- `ROADMAP.md`: intended direction; verify against code before updating it

Every retained `.3dshit` example must be related to a user-facing document or
to a development verification/design document. Remove orphaned examples during
documentation cleanup; do not keep an example solely because it predates the
current documentation structure.

## Development conventions

- Use C++20 and preserve `-Wall -Wextra -Wpedantic` cleanliness.
- Add focused tests for language behavior and regressions.
- Evaluation failures must not mutate the output document.
- Every interpreter feature must have deterministic diagnostics.
- Keep platform-independent logic out of renderer code.
- Avoid adding dependencies unless explicitly approved.
- Update `README.md` and `ROADMAP.md` when behavior changes.

## Immediate priorities

1. Continue the DSL with arithmetic, bounded repetition, and introspection.
2. Add structured inspection output for automation.
