# Linear-light rendering

The shared forward fragment shader treats authored part colors as sRGB. It
decodes RGB with the standard piecewise sRGB transfer function before diffuse
and specular lighting, then encodes the lit linear RGB back to sRGB for display
and PNG capture. Alpha is neither decoded nor encoded.

Live preview and PNG export use the same embedded shader, material cache, and
`draw_viewport_contents` path. No framebuffer-sRGB state or external color
profile is required, which keeps the conversion explicit and consistent in the
pinned Linux/Xvfb environment.

Verification on the ARM64 Linux image includes the normal renderer and capture
tests plus two independent Xvfb captures of `material-lighting.3dshit`. The two
PNG files were byte-identical, confirming deterministic output in the pinned
environment. Visual inspection confirms that diffuse face separation and
specular highlights remain intact after the conversion.
