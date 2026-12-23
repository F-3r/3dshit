# Use stylized lighting, materials, and effects

The renderer uses a shared soft-plastic material, directional sun,
hemispherical fill, and optional stylized effects. You can create different
looks by combining primitive colors, material response, camera pose, and
viewport lighting. Authored colors are decoded from sRGB for lighting and the
result is encoded back to sRGB for preview and PNG capture.

For a soft, saturated surface:

```forth
torus
  0.56 major-radius
  0.18 tube-radius
  "#f43f5e" color
add
```

For a translucent part, use an RGBA color or explicit opacity and blend mode:

```forth
sphere
  "#70bfff" color
  0.35 opacity
  alpha-blend
add
```

For material contrast between parts, set metallic, roughness, and specular
response independently. Each word creates a per-part override; values are
bounded to `0..1`, and multiple settings on one part are combined:

```forth
rounded-box
  "painted-metal" name
  "#64748b" color
  0.8 metallic
  0.25 roughness
  0.5 specular
add

sphere
  "rubber" name
  "#111827" color
  0 metallic
  0.9 roughness
  0.1 specular
add
```

The default soft-plastic material remains in effect for parts without a
material override. Material settings affect realtime lighting and PNG output
through the same renderer-independent model metadata.

Set the sun direction and intensity explicitly when a capture set must remain
visually consistent:

```forth
0.5 1 0.375 light-direction
0.85 light-intensity
```

Rounded primitives use interpolated normals. The renderer applies a gradual
diffuse ramp with a small amount of light wrapping past the geometric
terminator, avoiding a hard band on spheres. Flat primitive faces retain crisp
lighting because their normals are constant across each face.

## Add sky and ground fill

The fill model blends two colors according to the surface normal. `sky-color`
lights upward-facing surfaces, `ground-color` lights downward-facing surfaces,
and `fill-intensity` controls the combined strength:

```forth
"#9dccff" sky-color
"#d79a6b" ground-color
0.38 fill-intensity
```

Fill colors are sRGB hexadecimal strings. Intensity is bounded to `0..1`.
White sky and ground at intensity `0.18` are the compatibility defaults.

The complete comparison between a smooth sphere and flat-faced box is
[`environment-lighting.3dshit`](../examples/rendering/environment-lighting.3dshit).

## Add a rim light

Rim lighting creates a view-dependent edge accent:

```forth
"#c9e4ff" rim-color
0.28 rim-intensity
3 rim-power
```

`rim-intensity` is bounded to `0..1`, and `rim-power` to `1..16`. Lower power
spreads the accent farther across the surface; higher power keeps it close to
the silhouette. Intensity `0` disables the contribution exactly.

## Add outlines and contact shadows

Outlines and soft contact shadows are optional shared renderer passes:

```forth
"#172033" outline-color
0.075 outline-width

"#263348" shadow-color
0.5 shadow-opacity
0.8 shadow-softness
```

`outline-width` is bounded to `0..0.25`. It expands an inverted copy of each
primitive mesh, so it is best kept subtle; zero disables the pass.

`shadow-opacity` and `shadow-softness` are bounded to `0..1`. Contact shadows
are stylized ground-plane discs sized from each part, not physically precise
directional shadows. Opacity `0` disables the pass. They do not alter model
bounds or framing.

See
[`outlined-shadowed-asset.3dshit`](../examples/rendering/outlined-shadowed-asset.3dshit)
for the complete combination.

## Bevel edges and light a lens

The [salvage rover](../examples/tiny-salvage/assets/rover/reference-rover.3dshit)
uses a faceted housing, directional shadows between parts, and a glowing lens.
A minimal assembly uses these settings.

```text
3dshit 1
-0.34 1 0.61 light-direction
0.79 cast-shadow
0.82 occlusion
rounded-box 1.2 0.9 0.4 scale 0.25 corner-radius 1 bevel-segments "#48414a" color add
sphere 0 0 0.2 position 0.6 0.6 0.15 scale "#ffb622" color 1 emission add
point-light 0 0 0.42 position "#ffad40" color 3.6 intensity 0.95 range add
```

The corner radius scales with the shortest side. Use one bevel segment for
crisp facets or increase it for smoother transitions. Plain `cube` stays sharp.

`cast-shadow` uses the sun direction. `occlusion` darkens creases using
visible depth, so it can vary with the camera. Both default to zero.
`emission` brightens a surface and spreads its color into a soft halo.
The halo is a screen effect. Place a `point-light` just ahead of the lens to
light the surrounding housing. Increase `range` to reach nearby panels.
Point lights do not cast their own shadows.
Opaque and cutout parts contribute to the depth and glow passes.
Alpha-blended parts can be self-lit but do not cast shadows or generate bloom.

## Round a tire shoulder

Rotate the Y axis onto the axle after choosing the tire diameter and width.
Here the bevel radius is 37% of the 0.79 width. Five segments round each rim.

```text
3dshit 1
beveled-cylinder 32 sides 0.37 corner-radius 5 bevel-segments
  1.74 0.79 1.74 scale 0 0 90 rotation "#302e39" color add
```

## Export with transparency

All lighting and effect passes share the live-preview and PNG-capture path.
Transparent export adds no background:

```sh
./build/mac/3dshit render \
  docs/examples/rendering/outlined-shadowed-asset.3dshit \
  --output outlined-shadowed-asset.png \
  --transparent
```

The PNG uses straight-alpha RGB, including translucent model, outline, and
shadow edges, so compositing does not create dark fringes.

The earlier material and transparency example remains available as
[`stylized-asset.3dshit`](../examples/rendering/stylized-asset.3dshit).
