# Silhouette outlines and soft contact shadows

Optional stylized effects are stored in renderer-independent
`ViewportEffects` metadata and committed atomically with a successful model,
camera, and lighting evaluation. Capture checkpoints copy the same value used
by live preview.

The silhouette pass draws an expanded inverted hull using each primitive's
shared mesh, front-face culling, and a flat-color branch in the shared forward
shader. `outline-width` is bounded to `[0,0.25]`; zero skips the pass exactly.
`outline-color` accepts the language's hexadecimal RGB or RGBA strings.

The contact-shadow pass draws bounded, deterministic layered discs on the
editor ground plane. Disc size follows each part's X/Z scale, opacity decays
with its estimated height above the plane, and `shadow-softness` controls the
radius spread. `shadow-opacity` and `shadow-softness` are bounded to `[0,1]`;
zero opacity skips the pass exactly. This is a lightweight stylized contact
cue, not the separately deferred precise directional-shadow export.

Transparent capture clears to transparent black and runs these same passes.
Before PNG encoding, partially transparent framebuffer pixels are converted
from the premultiplied RGB produced by source-alpha blending to straight-alpha
RGB. Fully transparent pixels remain transparent black. This prevents dark
fringes while preserving translucent model, outline, and shadow edges.

The [`outline-shadow.3dshit`](../verification/outline-shadow.3dshit) fixture is
the fixed-camera visual check for both passes.
