# Output contract

The CLI's supported exported artifact is a PNG preview produced by `render` (or
the compatibility `--once --screenshot` form). PNG captures have bounded width
and height options, optional transparency, and a deterministic fixed render pose
when used in the pinned ARM64 Linux/Xvfb verification environment.

Model interchange/export is intentionally out of scope for the current language:
there is no OBJ, GLB, or glTF writer. Consequently, export-scale flags,
coordinate-system conversion, and validation in independent model viewers are
not promises of this project. Those concerns can be revisited when a concrete
model-export format is adopted.

`examples/png-output-contract.3dshit` demonstrates a fixed orthographic camera
and a three-part model. The hardened container test renders that source to a
non-empty 640x360 PNG and checks the expected part count through `inspect --json`.
