# Per-part transparency design

Transparency is a per-part rendering property for assets that mix opaque and
translucent surfaces, such as a collectible magnifying glass. A model should
be able to contain an opaque frame and a partially transparent blue lens in
the same PNG.

The initial implementation is available in language version 1. It is exercised
by `development/verification/transparency-study.3dshit` and the interpreter/renderer
verification captures listed in `development/verification/README.md`.

## Material defaults and overrides

Global material defaults describe the common surface response:

```text
metallic  = 0.0
roughness = 0.5
specular  = 0.25
opacity   = 1.0
blend     = opaque
```

Opacity and blend mode should default to opaque globally. Individual parts may
override them:

```forth
sphere
  "#70bfff" color
  0.35 opacity
  alpha-blend
  add
```

The existing RGBA color syntax may remain available for simple cases, but a
separate `opacity` word keeps color and compositing behavior distinct.

## Rendering behavior

The renderer should draw opaque parts first, then draw translucent parts with
alpha blending in back-to-front order. The supported initial modes should be:

- `opaque` — normal depth-tested rendering;
- `cutout` — discard pixels below an alpha threshold;
- `alpha-blend` — preserve partial transparency.

PNG export should preserve straight-alpha RGBA pixels. A transparent lens can
therefore show the game background through it after the game applies normal
alpha blending.

`opacity` is bounded to 0..1 and the blend words are `opaque`, `cutout`,
and `alpha-blend`. Opaque and cutout parts are drawn before alpha-blended
parts; the source order is the deterministic tie-breaker for translucent
parts.

This feature provides tinted transparent surfaces, not true optical
magnification or refraction. Those effects require a runtime game shader and
cannot be fully baked into a reusable PNG.

The implementation must keep mixed opaque/translucent models deterministic,
retain atomic evaluation, and validate opacity and blend-mode values.
