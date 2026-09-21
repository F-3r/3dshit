# Contact-shadow and ambient-occlusion evaluation

The base forward shader is stable and deterministic, but contact shadows and
ambient occlusion are intentionally kept as a renderer-pass follow-up. A
screen-space or baked pass would need extra render targets, alpha handling, and
driver-specific shader behavior; enabling it by default would invalidate the
current byte-stable PNG contract.

The current decision is to keep both effects disabled and document them as
optional future passes. The comparison fixture is
development/verification/stylized-recipes.3dshit; its screenshot is the baseline evidence for
the no-post-process path. Any future implementation must add a second explicit
mode, share it between live preview and PNG capture, and extend the
verification manifest with a separate visual artifact.
