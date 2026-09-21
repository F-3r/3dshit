# Keep asset framing stable

For turntables and frame-based animations, keep the canvas, fitted scale, and
logical origin consistent across every view.

Use these words before a `capture` checkpoint:

```forth
frame-fit
anchor-bottom
1.25 frame-padding
capture
```

`anchor-center` is the default. `anchor-bottom` is useful for characters and
vehicles whose feet or wheels should stay on one baseline. Use
`x y z anchor-custom` when the asset needs a custom logical origin.

Framing belongs to the capture pipeline, so it does not change the authored
part transforms or model bounds.

See the runnable
[`../examples/capture/turntable.3dshit`](../examples/capture/turntable.3dshit)
example for two checkpoints using the same framing settings.
