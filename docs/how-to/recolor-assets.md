# Recolor an imported component

Palette derivation keeps an asset source readable while producing bounded,
deterministic color variants. The example imports one flag component: each
flag is three horizontal stripes in `white-color-white` order, and each
reuse changes only the center stripe.

```forth
"#ef4444" constant palette
flag -3.3 0 0 position add

"#3b82f6" constant palette
flag 0 0 0 position add

"#8b5cf6" constant palette
flag 3.3 0 0 position add
```

`lighten` and `darken` take `( color amount -- color )`; `mix` takes
`( color color amount -- color )`. Amounts are finite and clamped to `[0,1]`:
zero returns the first color and one returns the target color. RGB channels are
rounded to the nearest byte. Six-digit colors remain six digits; an eight-digit
input preserves alpha and produces an eight-digit result. Invalid strings emit a
source-located diagnostic and the model transaction is discarded.

Imported components share the importing file's constants and evaluation state.
The component library defines one `flag` that reads the importing file's
`palette` constant at invocation time. Rebinding `palette` changes that shared
value between instances, so the same imported component is rendered three
times with different center stripes. This is the intended customization path
for imported components; the geometry is defined only once.

Imports are project-relative and include-once. The same canonical file imported
through two spellings is evaluated once, and a cycle terminates at the repeated
file. A later definition of an imported component wins with a deterministic
warning. Any missing import or evaluation error leaves the last valid live model
visible. The live watcher tracks the root and every successfully resolved
dependency, so editing a component triggers a fresh atomic evaluation.

The complete flag example is
[`../examples/recoloring/palette-recoloring.3dshit`](../examples/recoloring/palette-recoloring.3dshit),
with its imported definitions in
[`../examples/recoloring/components/palette-assets.3dshit`](../examples/recoloring/components/palette-assets.3dshit).
