# 3dshit language and command-line reference

This document describes language version 1 and the command-line interface
implemented by the current `3dshit` executable. A `.3dshit` file evaluates to
one model document: a sequence of primitive parts. Camera and lighting words
produce viewport metadata; they are not authored model parts.

## Source format

Input is UTF-8-like bytes interpreted as a stream of whitespace-separated
tokens. Spaces, tabs, carriage returns, and newlines separate tokens. A line
comment starts with `\`, `#`, or `//` and runs through the newline. Comments and
whitespace may precede a version declaration.

Tokens are:

- numbers accepted by the C library decimal parser (including signs and
  exponent notation), provided the result is finite;
- strings enclosed in `"` (a string cannot contain a raw newline); and
- words, which are any other non-whitespace sequence up to a quote, comment
  marker, or backslash.

The only string escapes are `\n`, `\t`, `\"`, and `\\`. Unknown escapes,
unterminated strings, and non-finite/out-of-range numbers are errors with a
1-based source line and column. Unknown words are errors when executed;
definitions that are never invoked and branches skipped by a conditional are
not executed.

An optional declaration must be the first executable tokens:

```forth
3dshit 1
cube add
```

The declaration selects language version 1. Numeric spellings such as `1`,
`1.0`, `+1`, and `01` select the same version. Version 0, fractional,
negative, unsupported, overflowing, or non-numeric versions fail. Omitting the
declaration selects version 1 for compatibility. `3dshit` is reserved and
cannot be used as a definition or constant name or elsewhere in a program.

Definitions use `: name ... ;`. They are local to one evaluation, may refer to
definitions declared later, cannot be nested, and cannot replace built-ins.
Constants use `value constant name`; values may be numbers or strings. Repeating
the binding updates an existing constant during the same evaluation. Constants
cannot replace built-ins or definitions.
`component name` marks an existing definition as instantiable. A component
word pushes a temporary instance; its transform words apply to the instance
and `add` expands it into ordinary parts. Components may nest and are
flattened atomically into the candidate model.

Stack notation uses `--` to separate consumed values from produced values.
`part` means an unfinished primitive. `add` is the operation that commits a
part to the candidate model.

## Words

### Model and transforms

| Word | Stack effect | Description |
| --- | --- | --- |
| `cube`, `wedge`, `cylinder`, `cone`, `sphere`, `plane`, `torus`, `capsule`, `pipe`, `rounded-box` | `( -- part )` | Create a primitive. |
| `name` | `( part string -- part )` | Set the part name. |
| `position` | `( part x y z -- part )` | Set translation. |
| `rotation` | `( part x y z -- part )` | Set Euler rotation in degrees. |
| `scale` | `( part x y z -- part )` | Set local-axis scale. |
| `pivot` | `( part x y z -- part )` | Set the local rotation/scale pivot. |
| `color` | `( part string -- part )` or `( part r g b -- part )` | Set `#RRGGBB`/`#RRGGBBAA` or normalized RGB (each 0..1). |
| `dup` | `( value -- value value )` | Duplicate the top value. |
| `add` | `( part -- )` | Validate and append the part to the candidate model, recording the active group path. |
| `sides`, `rings`, `segments` | `( part integer -- part )` | Set a bounded polygon, ring, or segment count in the inclusive range 3..64. |
| `top-radius`, `major-radius`, `tube-radius`, `corner-radius` | `( part number -- part )` | Set a bounded primitive radius in the range 0..4. |
| `bevel-segments` | `( part integer -- part )` | Set rounded-box bevel detail in the range 1..8. |
| `mirror-x`, `mirror-y`, `mirror-z` | `( part -- part )` | Mirror the unfinished part across its corresponding local axis. |
| `radial-add` | `( part count degrees -- )` | Add 1..64 deterministic copies around the local Y axis, rotating by `degrees` per copy. |
| `planar-add` | `( part x-count z-count spacing -- )` | Add a deterministic X/Z grid with counts 1..16 and positive spacing. |
| `opacity` | `( part number -- part )` | Set per-part opacity in the inclusive range 0..1. |
| `opaque`, `cutout`, `alpha-blend` | `( part -- part )` | Select the per-part blend mode; alpha parts render after opaque/cutout parts. |
| `begin`, `commit` | `( -- )` | Optional markers; the value stack must be empty. |

### Arithmetic and control

| Word | Stack effect | Description |
| --- | --- | --- |
| `+`, `-`, `*`, `/` | `( a b -- result )` | Numeric arithmetic; `/` rejects zero and all non-finite results are errors. |
| `times ... end` | `( count -- )` | Repeat the block; `count` is a non-negative integer. |
| `i` | `( -- index )` | Zero-based index of the innermost active `times` loop. |
| `if ... else ... then` | `( condition -- )` | Numeric zero selects the optional `else` branch; non-zero selects the first branch. |
| `constant` | `( value -- )` | Bind or update the following word name to a number or string. |
| `group` | `( string -- )` | Begin a non-empty named group. |
| `end-group` | `( -- )` | End the innermost group. |

Control markers are checked for matching throughout the complete file before
execution, including skipped branches. Definitions and loops may nest within
the configured bounds.

Primitive parameters are optional postfix refinements. Omitting them retains
the current defaults: cylinders and cones use 20 sides, spheres use 16 rings
and 16 segments, toruses use 24 major segments and 12 tube sides, and
rounded boxes use two bevel segments. Copies made by `radial-add` and
`planar-add` receive deterministic name suffixes and contiguous stable IDs.
Their active group path is copied unchanged.

Components are fixed-size reusable definitions. For example:

```forth
: wheel torus 0.5 major-radius add ;
component wheel
wheel 2 0 0 position add
```

The expanded parts retain deterministic definition-local names and group paths;
component transforms compose with local transforms. Expansion is bounded by the
existing instruction, call-depth, and part limits.

### Imports and derived colors

`import "path/file.3dshit"` includes a project-relative source file at that
position. Paths are canonicalized and include-once within one evaluation, so
cycles terminate and alternate spellings cannot duplicate definitions. Imported
source shares the root evaluation's definitions, constants, stack, model
transaction, diagnostics, and limits. The live watcher tracks the root and all
successfully resolved imports. A later definition may replace an earlier
definition only for a component name; the replacement is reported as a stable
warning. Missing, escaping, or invalid imports fail atomically.

| Word | Stack effect | Description |
| --- | --- | --- |
| `mix` | `( color color amount -- color )` | Mix two `#RRGGBB`/`#RRGGBBAA` strings; amount is clamped to 0..1. |
| `lighten` | `( color amount -- color )` | Blend RGB toward white with a clamped amount. |
| `darken` | `( color amount -- color )` | Blend RGB toward black with a clamped amount. |

Derivation amounts must be finite. RGB bytes are rounded deterministically;
invalid hexadecimal strings produce diagnostics. Six-digit results stay six
digits, while any eight-digit input preserves alpha in the result. See the
[`palette-recoloring.3dshit`](../examples/palette-recoloring.3dshit) fixture and
[`palette-recoloring.md`](palette-recoloring.md) guide.

### Introspection and viewport metadata

| Word | Stack effect | Description |
| --- | --- | --- |
| `words` | `( -- )` | Emit built-ins in registry order, then user words and constants in lexical order. |
| `describe` | `( string -- )` | Emit a built-in description, identify a user word, or describe a constant. |
| `validate` | `( -- )` | Validate the candidate model and emit `valid model: N part(s)`. |
| `camera-perspective` | `( -- )` | Orbiting perspective camera (default). |
| `camera-orthographic` | `( -- )` | Orbiting orthographic camera. |
| `camera-fixed-perspective` | `( -- )` | Fixed perspective camera. |
| `camera-fixed-orthographic` | `( -- )` | Fixed orthographic camera. |
| `light-direction` | `( x y z -- )` | Set a non-zero sun direction; it is normalized. |
| `light-intensity` | `( intensity -- )` | Set sun intensity in the inclusive range 0..1. |
| `camera-position`, `camera-target`, `camera-up` | `( x y z -- )` | Set explicit camera vectors. |
| `camera-fov`, `camera-zoom` | `( value -- )` | Set perspective FOV or orthographic zoom. |
| `camera-orbit` | `( yaw pitch distance -- )` | Set an explicit orbit camera pose. |
| `capture` | `( -- )` | Record a bounded model/camera checkpoint for CLI export. |
| `frame-fit` | `( -- )` | Fit the authored capture framing to model bounds. |
| `anchor-center`, `anchor-bottom` | `( -- )` | Select the center or bottom-center framing anchor. |
| `anchor-custom` | `( x y z -- )` | Select a custom framing anchor. |
| `frame-padding` | `( value -- )` | Set bounded framing padding. |

The last camera word wins. Defaults are orbit-perspective, direction `[0,1,0]`,
and intensity `1`.

## Bounds and atomic evaluation

With the default `InterpreterLimits`, one source is bounded to 1,048,576 bytes,
16,384 tokens, 1,024 stack values, 4,096 parts, and 16,384 bytes per string.
Execution is bounded to 65,536 instructions and call depth 64. Repetition is
bounded to 4,096 iterations and loop depth 64; group depth and mixed
conditional/repetition control depth are each 64. Exceeding a bound is a
source-located diagnostic.

Evaluation builds a private candidate. The caller's model (and live viewport's
last valid model) is swapped only after the complete file executes, the stack
and groups are closed, and validation succeeds. Any tokenization, syntax,
runtime, validation, read, or cancellation error leaves the previous model
unchanged. A failed JSON inspection reports `model: null` and a non-empty
`diagnostics` array.

## Command-line contract

```text
3dshit live FILE
3dshit inspect FILE [--json]
3dshit render FILE --output OUTPUT.png [--captures-dir DIR] [--width PIXELS] [--height PIXELS] [--transparent]
3dshit --once FILE --screenshot OUTPUT.png [--captures-dir DIR] [--width PIXELS] [--height PIXELS] [--transparent]
```

`live` opens the watched interactive viewport and returns the live-app status.
`inspect` evaluates once and prints introspection output, language, camera,
lighting, material defaults, and model count. With `--json`, it prints one JSON
object on stdout:

```json
{"schemaVersion":1,"ok":true,"languageVersion":1,"output":[],"warnings":[],
 "dependencies":[],
 "cameraMode":"orbit-perspective","lighting":{"direction":[0,1,0],"intensity":1},
 "material":{"default":{"metallic":0,"roughness":0.5,"specular":0.25},
             "perPartOverrides":[]},
 "model":{"partCount":0,"parts":[]},"diagnostics":[]}
```

`schemaVersion` is currently `1`. `warnings` contains deterministic component
override messages and does not make an evaluation fail. `dependencies` lists
the canonical root/import paths for file evaluations. `model`, `cameraMode`, and `lighting` are
null after an evaluation failure; `material` is null with them. The material
object contains the renderer-independent global default and a list of reserved
per-part override slots. `languageVersion` is null only when failure occurs
before language selection. Each diagnostic has `line`, `column`, and `message`.
Each model part also includes a `parameters` object in JSON inspection so
automation can verify bounded primitive geometry without depending on raylib.
JSON is written to stdout; ordinary diagnostics and CLI errors go to stderr.

`render` performs one fixed capture under the viewport renderer. `--output` is
required and must end in `.png`. `--width` and `--height` default to the
application defaults and must each be an integer from 16 through 4096.
`--transparent` preserves transparent background pixels. `--once` is a
compatibility spelling of the same capture operation, using required
`--screenshot` instead of `--output`.
`--captures-dir DIR` additionally writes numbered `capture-NNN.png` files and
`manifest.json` for each successful `capture` checkpoint; the final output is
still written to `--output`/`--screenshot`. Checkpoints are discarded when
evaluation fails.

Exit status is deterministic: `0` means the requested operation succeeded;
`1` means file I/O, evaluation/validation, window/render initialization, or PNG
export failed; `2` means invalid command syntax or option values (including a
missing output path, a repeated option that the command rejects, an unknown
option, or an out-of-range dimension). `inspect --json` still uses status 1
when `ok` is false.

## Versioning

This reference describes language version 1 and JSON schema version 1. A future
incompatible language requires a new `3dshit N` declaration and must preserve
the behavior of scripts that select supported versions. CLI and JSON additions
must retain the existing exit-status and atomic-evaluation guarantees.
