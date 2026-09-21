# Render a PNG

Render a source file without opening a persistent live session:

```sh
./build/mac/3dshit render docs/examples/basics/hello.3dshit \
  --output hello.png
```

The output path must end in `.png`. Set the canvas size with `--width` and
`--height` (16 through 4096 pixels):

```sh
./build/mac/3dshit render docs/examples/basics/hello.3dshit \
  --output hello.png --width 640 --height 360
```

Use `--transparent` to omit the grid, axes, sun marker, and overlay while
preserving the model's alpha:

```sh
./build/mac/3dshit render docs/examples/basics/hello.3dshit \
  --output hello.png --transparent
```

PNG preview export is the supported output format. See the [output
reference](../reference/output.md) for the complete contract.
