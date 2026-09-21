# Create your first asset

This tutorial builds a small low-poly asset, runs it in the live viewport, and
then renders a PNG preview.

## 1. Build 3dshit

From the repository root, build the macOS executable:

```sh
make mac
```

## 2. Start with an example

Open the included starter model:

```sh
./build/mac/3dshit live docs/examples/basics/hello.3dshit
```

The viewport watches the source file. Edit a value, save the file, and the
successful result appears in the next rendered frame.

## 3. Create a part

A primitive creates an unfinished part. Postfix words modify it, and `add`
commits it to the model:

```forth
3dshit 1

cube
  "body" name
  0 0.5 0 position
  1.5 0.5 1 scale
  "#38bdf8" color
add
```

Save that source as `my-asset.3dshit` and run:

```sh
./build/mac/3dshit live my-asset.3dshit
```

## 4. Add more parts

Assets are built by adding several independent parts:

```forth
cube "body" name 0 0.5 0 position 2 0.5 1 scale "#38bdf8" color add
sphere "top" name 0 1.35 0 position 0.55 0.55 0.55 scale "#fbbf24" color add
```

Use `group` and `end-group` when the parts form a logical region. Groups are
visible in inspection and selection, but do not change the model transforms.

## 5. Render a PNG

When the model looks right, export a preview:

```sh
./build/mac/3dshit render my-asset.3dshit --output my-asset.png
```

Continue with the [language reference](../reference/language.md) or the
[how-to guides](../how-to/index.md) for focused workflows.
