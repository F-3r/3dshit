# Capture multiple views

Use capture checkpoints when one source file should produce several PNG views.
The `capture` word records the current model and render metadata. Export the
checkpoints with `--captures-dir`:

```sh
./build/mac/3dshit render \
  docs/examples/capture/turntable.3dshit \
  --output turntable-final.png --captures-dir turntable
```

The directory receives numbered `capture-NNN.png` files and a `manifest.json`.
All checkpoints are discarded if the complete source evaluation fails.

Camera controls such as `camera-position`, `camera-target`, `camera-orbit`,
`camera-fov`, and `camera-zoom` can be changed between checkpoints. Use
`frame-fit`, `anchor-center`, `anchor-bottom`, `anchor-custom`, and
`frame-padding` to keep the asset aligned across a capture set.

For a smaller starting point, add `capture` after any committed part and use
the [capture command reference](../reference/cli.md).
