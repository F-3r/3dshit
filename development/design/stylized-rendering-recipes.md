# Stylized rendering recipes

2D game assets benefit from consistent material and lighting recipes. The
language-1 reference example `development/verification/stylized-recipes.3dshit` demonstrates
the implemented recipes built from the shared forward shader, alpha, camera,
and world-fixed sun controls; they are not separate DSL features.

## Core recipes

Useful documented targets include:

- soft gum: non-metallic, fairly rough, moderate specular response, and a
  saturated color;
- glossy plastic or metal: a light-colored silhouette, per-part `metallic`,
  `roughness`, and `specular` settings, and a bright fixed sun for baked
  highlights;
- blue translucent glass: per-part color and opacity with alpha blending;
- rim-lit: a controlled edge highlight, if an optional render pass is enabled;
- outlined or shadowed: optional post-processing applied during export.

Global material defaults and per-part overrides are the primary implementation
surface. The first three recipes should not require environment maps or game
scene data. Parts without those words use the shared soft-plastic defaults.

## Optional post-processing

Outlines, contact/drop shadows, rim lights, and ambient-occlusion-style
darkening remain renderer-pass follow-ups rather than material words. They are
evaluated separately from the core language design and remain disabled by
default.

A silhouette-only outline made from an off-screen alpha mask and dilation is a
good future option. A soft deterministic contact/drop shadow is preferable to
a full environment shadow system for the first optional pass.

Any optional pass must be shared by live preview and PNG capture, preserve
alpha correctly, and default to disabled so existing output remains stable.
