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
make test-core
make mac
./build/mac/3dshit
```

On Linux or in the toolchain container:

```sh
make test-headless
```

Do not discard or overwrite uncommitted work. The repository may initially
contain a fully untracked implementation.

## Project layout

- `include/3dshit/`: public C++ interfaces
- `src/`: implementation and CLI
- `tests/`: core tests
- `examples/`: example `.3dshit` models
- `vendor/raylib/`: pinned dependency
- `scripts/`: container/test helpers
- `ROADMAP.md`: intended direction; verify against code before updating it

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
