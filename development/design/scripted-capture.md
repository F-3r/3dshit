# Scripted camera and capture design

3dshit supports multiple deterministic PNG views from one source file.
This is useful for sprite turntables, short frame-based animations, and
debugging intermediate construction stages.

## Capture checkpoints

The DSL records the current model, camera, lighting, and material state
when it encounters:

```forth
capture
```

For example:

```forth
wheel
2 0 0 position
add
capture

wheel
-2 0 0 position
add
capture
```

`capture` creates an in-memory snapshot. It must not write files or render from
inside the interpreter. After the complete source succeeds, the renderer can
export all snapshots using deterministic names such as `capture-000.png`.
If evaluation fails, the snapshots are discarded with the candidate model.

## Scripted camera control

Camera state should be explicit and separate from model transforms:

```forth
camera-fixed-orthographic
0 0.75 8 camera-position
0 0.75 0 camera-target
capture
```

The camera words are:

```text
camera-position  ( x y z -- )
camera-target    ( x y z -- )
camera-up        ( x y z -- )  optional
camera-fov       ( degrees -- )
camera-zoom      ( value -- )   for orthographic mode
camera-orbit     ( yaw pitch distance -- )  convenience form
```

Each capture stores the camera state active at that point. Existing camera
words remain valid, and unspecified camera values retain deterministic
defaults.

## World-fixed lighting

The sun remains fixed in world coordinates while the camera changes:

```forth
0.5 1 0.25 light-direction
1 light-intensity
```

Camera orbit changes the view of the asset but does not rotate the sun. Object
rotation therefore changes the way surfaces receive the baked light, while
camera motion only changes the viewpoint. This keeps lighting consistent
across assets and frames.

## Scope

The initial design deliberately excludes interactive part lookup and mutable
scene editing. Procedural animation can be added later through frame-oriented
evaluation and loops. For now, users can change source-defined poses and
capture checkpoints manually.

Capture output is a deterministic image sequence with a manifest. Output paths
remain CLI concerns; source files describe capture intent but do not perform
unrestricted filesystem writes.

The language-1 implementation uses the capture word and the explicit
camera-position, camera-target, camera-up, camera-fov, camera-zoom, and
camera-orbit words. The CLI keeps filesystem access out of the DSL:
render FILE --output final.png --captures-dir DIR writes numbered checkpoint
PNGs and a deterministic manifest.json.
