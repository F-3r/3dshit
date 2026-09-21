# Precise floor-shadow export

This is a deferred design for exporting a model's directional shadow as a
separate 2D layer. It is not part of the current implementation priorities.

## Proposed behavior

The existing editor floor/grid acts as the shadow receiver. It is not authored
geometry and is never included in the model or asset bounds. A world-fixed sun
casts the shadow onto that floor plane.

When enabled, each capture may produce:

```text
asset-000.png
asset-000.shadow.png
```

The main asset image remains free of the shadow. The shadow image contains only
straight-alpha shadow pixels so the game can composite, tint, fade, offset, or
omit the shadow independently.

## DSL controls

The eventual DSL should optionally control:

- shadow enabled/disabled;
- shadow color;
- shadow opacity;
- shadow softness.

Defaults should be a restrained dark shadow with moderate opacity and softness.
Unspecified values retain those defaults. Shadow settings belong to capture
and render metadata, not to primitive geometry.

## Rendering and framing

The renderer would use the world-fixed directional sun and a shadow-depth pass
to calculate the projected shadow on the floor. A small filter can soften the
result while preserving the asset's stylized appearance.

Shadow pixels must not affect camera fitting, anchors, or asset bounds. The
shadow is a render layer and may be clipped by the fixed capture canvas.

The feature should share the live-preview and PNG-capture paths, preserve alpha
correctly, and remain deterministic across capture frames.

This design does not include arbitrary shadow receivers, environment shadows,
or full physically based self-shadowing.
