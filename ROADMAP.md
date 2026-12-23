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
- [x] Add more low-poly primitive shapes, starting with torus, capsule, pipe/ring, and rounded box; verified by [primitive-gallery.3dshit](development/verification/primitive-gallery.3dshit), [primitive-gallery.png](development/verification/primitive-gallery.png), and `make test-core`.
- [x] Define deterministic, bounded parameters for generated primitive geometry; verified by `make test-core` and the primitive-gallery inspection artifact.
- [x] Add optional postfix parameters with compatibility-preserving defaults to primitive families; see [primitive-gallery.3dshit](development/verification/primitive-gallery.3dshit), [Parameterized primitive design](development/design/parameterized-primitives.md), and the primitive-gallery screenshot/inspection evidence.
- [x] Reject primitive refinements that cannot affect the selected mesh (including unsupported shape/parameter pairs and zero radii that would select a default), with source-located diagnostics and atomic evaluation. Document the effective parameters and defaults for every shape in the [language reference](docs/reference/language.md).
- [x] Add centered beveled cylinders and bounded point lights with distance falloff, component placement, capture snapshots and JSON inspection.
- [x] Generate scale-aware rounded boxes with bounded corner radii and bevel subdivisions.
- [x] Add directional shadow mapping, screen-space ambient occlusion and depth-tested emissive bloom to live and PNG rendering.
- [ ] Generate capsule ends and enable the corresponding geometry refinements. A `capsule` still renders as a cylinder.
- [x] Add transform words for position, rotation, and scale.
- [x] Add a pivot transform word.
- [x] Add mirror operations across local X, Y, and Z axes; verified by the primitive-gallery screenshot and inspection artifact.
- [x] Add symmetry helpers for radial and planar repeated arrangements; verified by the same fixture and `make test-core`.
- [x] Preserve predictable part IDs, names, and group paths when mirror/symmetry expands geometry; verified by stable-name inspection assertions.
- [x] Add flat-color words using hexadecimal and numeric color values.
- [x] Add duplication with `dup`.
- [x] Add naming.
- [x] Add comments.
- [x] Add reusable `: name ... ;` definitions.
- [x] Add composable component definitions, instances, and postfix component `add` operations; see [component-showcase.3dshit](development/verification/component-showcase.3dshit), [Component composition design](development/design/component-composition.md), and [component-showcase.png](development/verification/component-showcase.png).
- [x] Add per-part opacity and blend modes for mixed opaque/translucent assets; see [transparency-study.3dshit](development/verification/transparency-study.3dshit), [Per-part transparency design](development/design/per-part-transparency.md), and [transparency-study.png](development/verification/transparency-study.png).
- [x] Add per-part material settings, including metallic, roughness, and specular response, using the renderer-independent material metadata already reserved on each part; see [stylized-rendering-recipes.md](development/design/stylized-rendering-recipes.md), [material-lighting.3dshit](development/verification/material-lighting.3dshit), and [material-lighting.png](development/verification/material-lighting.png).
- [x] Add numeric arithmetic with `+`, `-`, `*`, and `/`.
- [x] Add bounded Forth stack words (`drop`, `swap`, `over`, and `rot`) and numeric comparison/boolean words.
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
- [x] Exclude network, process execution, and unrestricted filesystem words.

### Intended interfaces

```sh
3dshit live model.3dshit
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
- [x] Pick the nearest rendered part with the mouse and show its stable part ID.
- [x] Select and highlight groups with Shift-click, including group inspection.
- [x] Keep camera orbit gestures distinct from click selection.
- [x] Keep the last valid model visible after a script error.
- [x] Display concise parse, runtime, and validation errors as an overlay.
- [x] Add orthographic and fixed camera modes through DSL words
- [x] Support fixed-size frame capture for tests and agent inspection.
- [x] Add scripted camera poses and capture checkpoints for deterministic multi-view and animation exports; see [capture-turntable.3dshit](development/verification/capture-turntable.3dshit), [Scripted camera and capture design](development/design/scripted-capture.md), [capture-turntable/manifest.json](development/verification/capture-turntable/manifest.json), and [capture-turntable.mp4](development/verification/capture-turntable.mp4).
- [x] Add stable asset framing, anchors, bounds fitting, and capture-set consistency; see [capture-turntable.3dshit](development/verification/capture-turntable.3dshit), [Asset framing and anchors](development/design/asset-framing.md), and the capture-turntable PNG set.
- [x] Make frame capture fully deterministic in the pinned ARM64 Linux/Xvfb capture environment; document visual-only portability across other drivers.
- [x] Add simple Lighting controls through DSL (sun position, intensity, etc)
- [x] Document stylized material and lighting recipes for gum, glossy, rim-lit, glass, outline, and shadow styles; evaluate optional post-processing separately; see [stylized-recipes.3dshit](development/verification/stylized-recipes.3dshit), [Stylized rendering recipes](development/design/stylized-rendering-recipes.md), and [stylized-recipes.png](development/verification/stylized-recipes.png).
- [ ] **Not now:** Add optional precise floor-shadow layers with independent PNG export; see [Precise floor-shadow export](development/design/precise-shadow-export.md).

### Material and realtime-lighting follow-up

- [x] Replace the current per-part tint with a shared forward shader that uses
  transformed mesh normals for realtime directional lighting.
- [x] Ship a built-in neutral 1x1 albedo and soft-plastic material defaults
  (non-metallic, moderately rough, low specular); do not require external
  material files for PNG output.
- [x] Keep live preview and PNG capture on the exact same shader, material, and
  draw path.
- [x] Store material style as renderer-independent metadata with a global
  default and reserved per-part override slots for future DSL words.
- [x] Add a lighting/material example, JSON inspection assertions, and a
  versioned ARM64/Xvfb screenshot proving visible face shading and preview/PNG
  parity.
- [x] Evaluate contact shadows and ambient occlusion as a separate follow-up; see [contact-ao-evaluation.md](development/design/contact-ao-evaluation.md) and [stylized-recipes.png](development/verification/stylized-recipes.png).
  after the base shader is stable.
- [x] Add an explicit linear-light rendering pipeline: decode authored sRGB
  colors before lighting and encode the final RGB output back to sRGB, with
  deterministic live-preview and ARM64/Xvfb PNG parity; see
  [Linear-light rendering](development/design/linear-light-rendering.md).
- [x] Replace the hard-coded `0.18` ambient floor with a bounded,
  deterministic sky/ground fill model so shadowed faces retain color instead
  of falling toward black; see [Hemispherical fill lighting](development/design/hemispherical-fill-lighting.md).
- [x] Add atomic viewport words for the fill model: `sky-color`,
  `ground-color`, and `fill-intensity`. Bound numeric inputs, reuse the
  language's hexadecimal color values, include the resolved settings in
  structured inspection output, and preserve the last valid settings when
  evaluation fails; see [Hemispherical fill lighting](development/design/hemispherical-fill-lighting.md).
- [x] Add an optional subtle rim-light contribution that works with the fill
  model and remains consistent between live preview and PNG capture; see
  [Rim lighting](development/design/rim-lighting.md).
- [x] Add bounded `rim-color`, `rim-intensity`, and `rim-power` viewport words;
  make zero intensity the deterministic disabled state; see
  [Rim lighting](development/design/rim-lighting.md).
- [x] Add optional silhouette outlines and soft contact shadows as shared
  renderer passes, preserving alpha at asset edges; see
  [Silhouette outlines and soft contact shadows](development/design/outline-contact-shadow.md).
- [x] Add bounded viewport words for optional post-processing: `outline-color`,
  `outline-width`, `shadow-color`, `shadow-opacity`, and `shadow-softness`.
  Make zero width or opacity the deterministic disabled state and expose all
  resolved values through structured inspection; see
  [Silhouette outlines and soft contact shadows](development/design/outline-contact-shadow.md).
- [x] Keep asset exports transparent through all lighting and post-processing
  work; do not introduce an export background color. Verify that transparent
  pixels remain transparent and that translucent edges retain correct RGB and
  alpha in the ARM64 Linux/Xvfb capture path; verified by the straight-alpha
  render-option regression and the `outline-shadow.3dshit` transparent capture.

## 6. Define scripts and projects

- [x] Use `.3dshit` as the canonical source format.
- [x] Ensure projects can build without network access.
- [x] Add representative example scripts and interpreter tests.

## 7. Add output formats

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

## 9. Share components and derive colors

The next language extension should provide reusable source inclusion and
bounded color derivation helpers.

- [x] Add project-relative, include-once `import` with shared evaluation state, dependency watching, atomic reload behavior, and deterministic component-override warnings; see [Import system](development/design/import-system.md).
- [x] Add bounded hexadecimal color-string derivation words `mix`, `lighten`, and `darken`, with deterministic clamping and invalid-color diagnostics; see [Recolor an imported component](docs/how-to/recolor-assets.md).

## 10. Usage guides and examples

- [x] Add a palette-style recoloring guide showing ordinary constants, imported components, and `mix`/`lighten`/`darken` variants for red, blue, and violet assets; see [Recolor an imported component](docs/how-to/recolor-assets.md) and [palette-recoloring.3dshit](docs/examples/recoloring/palette-recoloring.3dshit).
- [x] Add a component-customization guide showing how reusable components expose caller-defined constants, how callers rebind those values between instances, and how imported component libraries document customization points; see [Customize a component with caller-defined constants](docs/how-to/customize-components.md), [customizable-wheel.3dshit](docs/examples/components/customizable-wheel.3dshit), and [customizable-lanterns.3dshit](docs/examples/components/customizable-lanterns.3dshit).
