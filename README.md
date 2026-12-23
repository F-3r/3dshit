# 3dshit

`3dshit` is a live-coding tool for creating and exporting low-poly 3D game
assets. A `.3dshit` file describes one model using a small Forth-like language.
Edit the source, see the result in the viewport, and export a PNG when it is
ready. The language includes transforms, colors, opacity and per-part material
controls, parameterized components, arithmetic, bounded repetition,
conditionals, stack manipulation,
and numeric logic for procedural asset construction. The shared renderer
supports linear-light directional and sky/ground lighting, optional rim light,
beveled boxes and cylinders, up to eight point lights, silhouette outlines, ground contact shadows, directional
shadows, ambient occlusion, emissive bloom, and straight-alpha PNG export.
The [salvage rover](docs/examples/tiny-salvage/assets/rover/reference-rover.3dshit)
combines these surface and lighting controls.

## Start here

Build the native macOS preview:

```sh
make mac
```

Open the starter model:

```sh
./build/mac/3dshit live docs/examples/basics/hello.3dshit
```

Then follow the [first-asset tutorial](docs/tutorials/first-asset.md).

## User documentation

- [Documentation home](docs/README.md)
- [Tutorials](docs/tutorials/first-asset.md)
- [How-to guides](docs/how-to/index.md)
- [Language reference](docs/reference/language.md)
- [CLI reference](docs/reference/cli.md)
- [Output reference](docs/reference/output.md)
- [User examples](docs/examples/README.md)
- [Stylized lighting, materials, and effects](docs/how-to/style-assets.md)

Inspect a source file without opening the viewport:

```sh
./build/mac/3dshit inspect docs/examples/language/introspection.3dshit --json
```

Render a PNG:

```sh
./build/mac/3dshit render docs/examples/basics/hello.3dshit --output hello.png
```

## Development documentation

Contributor documentation, design notes, specifications, reproducible-build
instructions, and verification fixtures live under
[`development/`](development/README.md). The project roadmap and contributor
instructions remain at the repository root.
