# Model and viewport are separate

A `.3dshit` file defines one model asset: a sequence of named or unnamed
primitive parts. The camera, grid, axes, sun marker, and viewport selection are
editor concerns rather than model parts.

Camera and lighting words therefore affect rendering metadata without changing
the model document. The same source can be inspected, rendered to PNG, or
opened in a live viewport without adding editor geometry to the asset.

This separation is useful when an asset is exported for a game: the game can
choose its own camera and environment while the source remains responsible for
the asset's geometry, transforms, colors, and part structure.

Try the complete models in
[`docs/examples/basics/robot.3dshit`](../examples/basics/robot.3dshit) and
[`docs/examples/basics/spiral-tower.3dshit`](../examples/basics/spiral-tower.3dshit).
