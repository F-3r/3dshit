# 3dshit Roadmap

3dshit is a dependency-conscious, code-first low-poly live-coding environment. A model is described by a Forth-like source file and rendered as flat-colored primitive geometry. A continuously running graphical viewport watches that file, reevaluates it after changes, and reflects successful evaluations immediately.

Each `.3dshit` file defines one model asset or character assembled from parts. 3dshit is not a world or scene-composition tool. The viewport camera, grid, axes, and lighting are editor/runtime concerns and are not part of the authored model.

## Principles

- Make code the primary and complete control interface.
- Use one source file as the canonical input to a live session.
- Treat one source file as one exported model asset.
- Keep viewport camera, grid, axes, and lighting out of the model format.
- Keep the graphical renderer live and responsive while code is evaluated.
- Apply successful edits atomically without interrupting the render loop.
- Prefer simple, object-oriented C++ over framework-heavy architecture.
- Keep the language small, deterministic, inspectable, and agent-friendly.
- Keep third-party code minimal, pinned, auditable, and vendored.
- Do not require npm or a JavaScript package manager.
- Run automated builds and tests in an isolated container.
- Support a native macOS build for interactive previews.
- Keep headless operation available for agents, tests, and export.

## 1. Set up the development environment

- [x] Create the initial C++ project structure.
- [x] Add a minimal raylib application that renders a known model.
- [x] Vendor a pinned raylib release and record its source and checksum.
- [x] Add a native macOS build using Apple Clang and Make.
- [x] Add a Linux ARM64 container build using a pinned base image.
- [x] Run the container as a non-root user with minimal privileges.
- [x] Add an Xvfb-based smoke test for headless rendering.
- [x] Store screenshots and other test artifacts in `test-results/`.
- [x] Disable container networking during normal builds and tests.
- [x] Document the native and container workflows.

### Completion criteria

- `make mac` builds 3dshit without Homebrew, npm, Cargo, Conan, or vcpkg.
- The native executable opens a preview window on macOS.
- The container builds successfully on ARM64.
- The headless smoke test renders a known model and writes a screenshot.
- Repeated builds do not download dependencies.

## 2. Build the model document

- [x] Define `ModelDocument`, `Part`, `Transform`, `Color`, and `PartCatalog`.
- [x] Keep the document model independent from raylib types.
- [x] Give every created object a stable identifier.
- [x] Ensure a document represents exactly one model asset composed of parts.
- [x] Exclude authored cameras, lights, environments, and world-level entities.
- [x] Add document validation with structured diagnostics.
- [x] Run platform-independent core tests natively on macOS and Linux.

## 3. Build the Forth-like language

- [x] Implement tokenizer, value stack, and interpreter.
- [x] Add a general word registry for built-ins.
- [x] Extend the word registry with per-evaluation user definitions.
- [x] Document every implemented word with its stack effect.
- [x] Add primitive words for cube, wedge, cylinder, cone, sphere, and plane.
- [x] Add transform words for position, rotation, and scale.
- [x] Add a pivot transform word.
- [x] Add flat-color words using hexadecimal and numeric color values.
- [x] Add duplication with `dup`.
- [x] Add naming.
- [x] Add comments.
- [x] Add reusable `: name ... ;` definitions.
- [x] Add numeric arithmetic with `+`, `-`, `*`, and `/`.
- [x] Add bounded repetition with `times`, `i`, and `end`.
- [x] Add grouping.
- [x] Add immutable per-evaluation constants.
- [x] Add additional basic control flow.
- [x] Add `words`, `describe`, and `validate` introspection words.
- [x] Version the language and reject incompatible scripts clearly.

### Example

```forth
begin

cube
  "body" name
  0 0.5 0 position
  2 1 3 scale
  "#d97706" color
add

commit
```

## 4. Add file-driven live evaluation

- [x] Execute a script from a file.
- [x] Start a persistent graphical session with `3dshit live`.
- [x] Watch the active source file and detect replacement as well as in-place writes.
- [x] Trigger reevaluation immediately for every observed file change, with no debounce delay.
- [x] Read the current file contents and reevaluate the complete file after each change.
- [x] Assign evaluations increasing generations.
- [x] Queue model-document updates safely between render frames.
- [x] Return structured JSON results and errors when requested.
- [x] Treat each complete file evaluation as an atomic transaction.
- [x] Replace the rendered model only after successful evaluation and validation.
- [x] Preserve the last valid model when reading, parsing, or evaluation fails.
- [x] Add deterministic exit codes for the implemented CLI commands.
- [x] Add limits for tokens, stack depth, string size, and model part count.
- [x] Add explicit instruction and call-depth limits.
- [ ] Add an explicit total-memory limit.
- [x] Exclude network, process execution, and unrestricted filesystem words.

### Intended interfaces

```sh
3dshit live model.3dshit
3dshit build model.3dshit --output model.glb
3dshit render model.3dshit --output preview.png
3dshit inspect model.3dshit --json
```

## 5. Build the real-time graphical renderer

- [x] Render the interpreted model continuously using raylib.
- [x] Apply committed model changes on the next rendered frame.
- [x] Move interpretation off the render/input path so expensive evaluations cannot stall a frame.
- [x] Add an orbiting perspective camera controlled by the mouse.
- [x] Render a ground grid and world axes.
- [x] Preserve the preview camera across successful reloads.
- [x] Keep the last valid model visible after a script error.
- [x] Display concise parse, runtime, and validation errors as an overlay.
- [x] Add orthographic and fixed camera modes through DSL words
- [x] Support fixed-size frame capture for tests and agent inspection.
- [x] Make frame capture fully deterministic in the pinned ARM64 Linux/Xvfb capture environment; document visual-only portability across other drivers.
- [x] Add simple Lighting controls through DSL (sun position, intensity, etc)

### Material and realtime-lighting follow-up

- [ ] Replace the current per-part tint with a shared forward shader that uses
  transformed mesh normals for realtime directional lighting.
- [ ] Ship a built-in neutral 1x1 albedo and soft-plastic material defaults
  (non-metallic, moderately rough, low specular); do not require external
  material files for PNG output.
- [ ] Keep live preview and PNG capture on the exact same shader, material, and
  draw path.
- [ ] Store material style as renderer-independent metadata with a global
  default and reserved per-part override slots for future DSL words.
- [ ] Add a lighting/material example, JSON inspection assertions, and a
  versioned ARM64/Xvfb screenshot proving visible face shading and preview/PNG
  parity.
- [ ] Evaluate contact shadows and ambient occlusion as a separate follow-up
  after the base shader is stable.

## 6. Define scripts and projects

- [x] Use `.3dshit` as the canonical source format.
- [ ] Define safe, project-relative script inclusion.
- [ ] Support reusable local libraries of shapes and procedures.
- [ ] Add deterministic formatting or canonical output where useful.
- [x] Ensure projects can build without network access.
- [x] Add representative example scripts and interpreter tests.
- [ ] Add a formal language conformance test suite.

## 7. Add output formats

- [ ] Export OBJ as the first simple interchange format.
- [ ] Export GLB/glTF while preserving flat colors and transforms.
- [x] Export PNG previews at the viewport's fixed dimensions.
- [x] Add configurable PNG dimensions and transparency.

## 8. Harden and release

- [x] Fuzz the tokenizer and interpreter with bounded inputs.
- [x] Test malformed and adversarial scripts.
- [x] Add resource limits and clean cancellation for agent-generated programs.
- [x] Test complex models and optimize repeated primitives.
- [x] Add macOS and Linux release packaging.
- [x] Document licenses, vendored code, and reproducible build steps.
- [x] Publish the language reference and command-line contract.
