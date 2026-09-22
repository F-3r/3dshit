# Rim lighting

The shared forward shader provides an optional view-dependent rim contribution
after direct and hemispherical fill lighting. It computes a bounded Fresnel-like
term from the world normal and view direction, raises it to `rim-power`, scales
it by `rim-intensity`, and applies the decoded sRGB `rim-color` to the part's
linear albedo. The result is encoded with the rest of the linear-light output.

Language 1 exposes `rim-color`, `rim-intensity`, and `rim-power`. Intensity is
bounded to `[0,1]`, power to `[1,16]`, and colors use the existing hexadecimal
parser. The deterministic defaults are white, zero intensity, and power three;
zero intensity therefore disables the contribution exactly for existing files.

The values live in `ViewportLighting`, participate in atomic evaluation and
capture snapshots, and appear in structured inspection output. The
[`fill-lighting.3dshit`](../verification/fill-lighting.3dshit) fixture exercises
the rim and fill models together through the shared live/capture draw path.
