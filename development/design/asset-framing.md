# Asset framing and anchors

Multi-view and animation exports need stable image placement. Every capture in
one asset set should use the same canvas, scale, camera framing, and logical
origin so the sprite does not wobble when the view or pose changes.
The language-1 implementation is exercised by `development/verification/capture-turntable.3dshit`.

The framing design should support:

- fixed output dimensions and transparent margins;
- fitting the model bounds with deterministic padding;
- a logical anchor such as center, bottom-center, or a custom point;
- an explicit camera target independent from the asset's world origin;
- capture-set consistency checks for bounds and scale.

Framing metadata belongs to the capture/export pipeline, not to individual
primitive geometry. The same evaluated model and capture plan should produce
identical framing on every supported renderer.

Use `frame-fit` to fit the evaluated bounds with deterministic padding,
`anchor-center` (the default), `anchor-bottom`, or
`x y z anchor-custom` to select the logical anchor. `frame-padding` accepts
values from 1 through 4. These settings are captured with each checkpoint,
and `render --captures-dir DIR` writes `capture-000.png`, subsequent images,
and a `manifest.json` beside the final `--output` image.
