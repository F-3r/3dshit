# Use stylized lighting and materials

The renderer uses a shared soft-plastic material and a directional sun. You can
create different looks by combining primitive colors, opacity, camera pose, and
light direction.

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

Set the sun direction and intensity explicitly when a capture set must remain
visually consistent:

```forth
0.5 1 0.375 light-direction
0.85 light-intensity
```

Post-processing effects such as outlines, contact shadows, and ambient
occlusion are not part of the current user-facing renderer contract.

The complete runnable example is
[`../examples/rendering/stylized-asset.3dshit`](../examples/rendering/stylized-asset.3dshit).
