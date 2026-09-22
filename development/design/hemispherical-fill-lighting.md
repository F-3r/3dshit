# Hemispherical fill lighting

The forward shader uses a bounded sky/ground fill instead of a hard-coded
ambient scalar. It blends the two authored sRGB colors according to the world
normal's Y component, decodes the blend to linear light, scales it by
`fill-intensity`, and multiplies it by the part's linear albedo. Direct sun and
specular contributions are then added in the same linear-light calculation.

Language 1 exposes three atomic viewport words:

- `sky-color ( color -- )`
- `ground-color ( color -- )`
- `fill-intensity ( intensity -- )`

Colors use the existing `#RRGGBB` or `#RRGGBBAA` parser. Fill intensity must be
finite and within `[0,1]`. The default colors are white and the default
intensity is `0.18`, preserving the previous neutral ambient appearance for
existing scripts. A failed evaluation publishes no lighting result, so the
live application retains all settings from its last valid generation.

Structured inspection reports the resolved RGBA colors and fill intensity in
the `lighting` object. Live preview, ordinary PNG capture, and capture
checkpoints all carry the same `ViewportLighting` value through the shared
draw path. The [`fill-lighting.3dshit`](../verification/fill-lighting.3dshit)
fixture provides a fixed-camera visual check with contrasting cool sky and warm
ground colors.
