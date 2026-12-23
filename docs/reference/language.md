# 3dshit language reference

This document describes language version 1 implemented by the current
`3dshit` executable. A `.3dshit` file evaluates to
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
Components may declare up to 16 local numeric or string parameters with
`: name { parameter ... } ... ;`. The call consumes arguments in declaration
order and captures them in the unfinished instance. The values are available
inside that expansion, shadow global constants, and do not change if the
caller later rebinds a constant. Names must be unique and may not be built-in,
reserved, or user-defined words. Ordinary definitions cannot have parameters. `describe`
lists a component's parameter names.

Stack notation uses `--` to separate consumed values from produced values.
`part` means an unfinished primitive. `add` is the operation that commits a
part to the candidate model.

## Words

### Model and transforms

| Word | Stack effect | Description |
| --- | --- | --- |
| `cube`, `wedge`, `cylinder`, `beveled-cylinder`, `cone`, `sphere`, `plane`, `torus`, `capsule`, `pipe`, `rounded-box` | `( -- part )` | Create a primitive. |
| `name` | `( part string -- part )` | Set the part name. |
| `position` | `( part x y z -- part )` | Set translation. |
| `rotation` | `( part x y z -- part )` | Set Euler rotation in degrees. |
| `scale` | `( part x y z -- part )` | Set local-axis scale. |
| `pivot` | `( part x y z -- part )` | Set the local rotation/scale pivot. |
| `color` | `( part string -- part )` or `( part r g b -- part )` | Set `#RRGGBB`/`#RRGGBBAA` or normalized RGB (each 0..1). |
| `dup` | `( value -- value value )` | Duplicate the top value. |
| `drop` | `( value -- )` | Discard the top value. |
| `swap` | `( a b -- b a )` | Exchange the top two values. |
| `over` | `( a b -- a b a )` | Copy the second value to the top. |
| `rot` | `( a b c -- b c a )` | Move the third value to the top. |
| `add` | `( part -- )` | Validate and append the part to the candidate model, recording the active group path. |
| `sides`, `rings`, `segments` | `( part integer -- part )` | Set a supported mesh count in the inclusive range 3..64; see the shape table below. |
| `top-radius`, `major-radius`, `tube-radius` | `( part number -- part )` | Set a supported primitive radius; see the shape table below. |
| `corner-radius`, `bevel-segments` | `( part number -- part )` | For `rounded-box` and `beveled-cylinder`, radius is a fraction of the shortest scaled side in (0, 0.5]. Use 1–8 segments per cylinder rim or box half bevel. |
| `mirror-x`, `mirror-y`, `mirror-z` | `( part -- part )` | Mirror the unfinished part across its corresponding local axis. |
| `radial-add` | `( part count degrees -- )` | Add 1..64 deterministic copies around the local Y axis, rotating by `degrees` per copy. |
| `planar-add` | `( part x-count z-count spacing -- )` | Add a deterministic X/Z grid with counts 1..16 and positive spacing. |
| `opacity` | `( part number -- part )` | Set per-part opacity in the inclusive range 0..1. |
| `metallic` | `( part number -- part )` | Set per-part metallic response in the inclusive range 0..1. This creates or updates the part's material override. |
| `roughness` | `( part number -- part )` | Set per-part roughness in the inclusive range 0..1. This creates or updates the part's material override. |
| `specular` | `( part number -- part )` | Set per-part specular response in the inclusive range 0..1. This creates or updates the part's material override. |
| `emission` | `( part number -- part )` | Blend toward self-lit color and control bloom from 0 to 1. Default 0. |
| `opaque`, `cutout`, `alpha-blend` | `( part -- part )` | Select the per-part blend mode; alpha parts render after opaque/cutout parts. |
| `begin`, `commit` | `( -- )` | Optional markers; the value stack must be empty. |

### Arithmetic and control

| Word | Stack effect | Description |
| --- | --- | --- |
| `+`, `-`, `*`, `/` | `( a b -- result )` | Numeric arithmetic; `/` rejects zero and all non-finite results are errors. |
| `=`, `<`, `>`, `<=`, `>=` | `( a b -- flag )` | Numeric comparisons producing `1` for true and `0` for false. |
| `not` | `( value -- flag )` | Produce `1` for zero and `0` for non-zero. |
| `and`, `or` | `( a b -- flag )` | Logical numeric operations; zero is false and non-zero is true. |
| `times ... end` | `( count -- )` | Repeat the block; `count` is a non-negative integer. |
| `i` | `( -- index )` | Zero-based index of the innermost active `times` loop. |
| `if ... else ... then` | `( condition -- )` | Numeric zero selects the optional `else` branch; non-zero selects the first branch. |
| `constant` | `( value -- )` | Bind or update the following word name to a number or string. |
| `group` | `( string -- )` | Begin a non-empty named group. |
| `end-group` | `( -- )` | End the innermost group. |

Control markers are checked for matching throughout the complete file before
execution, including skipped branches. Definitions and loops may nest within
the configured bounds.

Primitive parameters are optional postfix refinements. Only the combinations
below change rendered geometry. Using a refinement on any other shape fails
at the refinement word with a source-located diagnostic and aborts evaluation.

| Shape | Effective refinements and defaults | Rendered geometry |
| --- | --- | --- |
| `cube` | None | Unit cube. |
| `wedge` | None | Fixed wedge. |
| `plane` | None | Thin unit box (0.02 high). |
| `beveled-cylinder` | `sides` (24), `corner-radius` (0.14), `bevel-segments` (3) | Centered on the origin along Y, with diameter and height 1 and quarter-circle rims. |
| `cylinder` | `sides` (20) | Y-axis cylinder, radius 0.5 and height 1. |
| `cone` | `sides` (20), `top-radius` (0) | Y-axis cone, base radius 0.5 and height 1. Positive top radius makes a capped frustum. |
| `sphere` | `rings` (16), `segments` (16) | Radius 0.5 sphere. |
| `torus` | `sides` (24), `rings` (12), `major-radius` (0.65), `tube-radius` (0.22) | Torus around the Y axis. |
| `pipe` | `sides` (20), `rings` (12), `major-radius` (0.55), `tube-radius` (0.18) | Torus with different defaults. |
| `capsule` | `sides` (16), `tube-radius` (0.28) | Currently a cylinder of height 1.45; it has no rounded ends. |
| `rounded-box` | `corner-radius` (0.18), `bevel-segments` (2) | Unit box with rounded edges. One segment gives a faceted finish. |

Counts are integers in 3..64. `top-radius` is in 0..4; the other supported
radii must be greater than 0 and at most 4. All radii are in unscaled local
space. `scale` changes the final dimensions. Copies made by `radial-add` and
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
The parent scales a child position, rotates it in X/Y/Z Euler order about the
parent pivot, then translates it. Scale, rotation, and pivot remain part of the
child transform. Uniform-magnitude signed scales may mirror a component;
child Euler signs are adjusted to keep that reflection consistent. A child
rotation after a nonuniform parent scale can create
shear and is rejected. When both parent and child rotate, they must use the
same single axis; other combinations fail with a diagnostic.

`top-radius` sets the upper radius of a cone in its unit local space. Zero
retains a pointed cone; a positive radius generates a capped, flat-shaded
frustum. Apply `scale` to change its final width, height, and depth.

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
[`palette-recoloring.3dshit`](../examples/recoloring/palette-recoloring.3dshit) fixture and
[`recolor-assets.md`](../how-to/recolor-assets.md) guide.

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
| `point-light` | `( -- light )` | Start a white light at the origin. Use `position` and `color` as for parts, then `add` to commit it. |
| `intensity` | `( light number -- light )` | Set brightness in [0, 16], default 1. Color alpha multiplies brightness. |
| `range` | `( light number -- light )` | Set the cutoff distance in [0.001, 256] world units, default 1. |
| `light-direction` | `( x y z -- )` | Set a non-zero sun direction; it is normalized. |
| `light-intensity` | `( intensity -- )` | Set sun intensity in the inclusive range 0..1. |
| `sky-color` | `( color -- )` | Set the sRGB color illuminating upward-facing surfaces. |
| `ground-color` | `( color -- )` | Set the sRGB color illuminating downward-facing surfaces. |
| `fill-intensity` | `( intensity -- )` | Set hemispherical fill intensity in the inclusive range 0..1. |
| `rim-color` | `( color -- )` | Set the sRGB rim-light color. |
| `rim-intensity` | `( intensity -- )` | Set rim intensity in the inclusive range 0..1; zero disables it. |
| `rim-power` | `( power -- )` | Set bounded rim falloff in the inclusive range 1..16. |
| `outline-color` | `( color -- )` | Set the sRGB silhouette-outline color. |
| `outline-width` | `( width -- )` | Set local-space outline expansion in 0..0.25; zero disables it. |
| `shadow-color` | `( color -- )` | Set the sRGB soft contact-shadow color. |
| `shadow-opacity` | `( opacity -- )` | Set contact-shadow opacity in 0..1; zero disables it. |
| `cast-shadow` | `( strength -- )` | Set directional shadows between surfaces from 0 to 1. Default 0. |
| `occlusion` | `( strength -- )` | Set screen-space ambient occlusion from 0 to 1. Default 0. |
| `shadow-softness` | `( softness -- )` | Set deterministic contact-shadow softness in 0..1. |
| `camera-position`, `camera-target`, `camera-up` | `( x y z -- )` | Set explicit camera vectors. |
| `camera-fov`, `camera-zoom` | `( value -- )` | Set perspective FOV or orthographic zoom. |
| `camera-orbit` | `( yaw pitch distance -- )` | Set an explicit orbit camera pose. |
| `capture` | `( -- )` | Record a bounded model/camera checkpoint for CLI export. |
| `frame-fit` | `( -- )` | Fit the authored capture framing to model bounds. |
| `anchor-center`, `anchor-bottom` | `( -- )` | Select the center or bottom-center framing anchor. |
| `anchor-custom` | `( x y z -- )` | Select a custom framing anchor. |
| `frame-padding` | `( value -- )` | Set bounded framing padding. |

Up to eight point lights accumulate in `lighting.pointLights`. Each capture stores
the lights added so far. Component transforms move their positions while range
stays in world units. They illuminate surfaces with diffuse and specular light
that fades to zero at the cutoff. Only the sun casts directional shadows.
Lights have no mesh, part ID or effect on framing.

The last setting wins for other camera and lighting words. Defaults are orbit-perspective, sun
direction `[0,1,0]`, sun intensity `1`, white sky and ground fill, fill
intensity `0.18`, white rim color, rim intensity `0`, and rim power `3`.
Lighting settings are committed atomically with the model and are included in
structured inspection output. Outline and shadow settings are likewise atomic
viewport metadata, exposed in the inspection `effects` object. Both passes are
disabled by default.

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

## Versioning

This reference describes language version 1 and JSON schema version 1. A future
incompatible language requires a new `3dshit N` declaration and must preserve
the behavior of scripts that select supported versions. CLI and JSON additions
must retain the existing exit-status and atomic-evaluation guarantees.
