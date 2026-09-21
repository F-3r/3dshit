# Component composition design

This document records the reusable higher-level model constructs implemented
for language version 1: wheels, bumpers, doors, cabins, and complete vehicles
can be authored as flattened components. The proof fixture is covered by the
interpreter tests and `development/verification/component-showcase.3dshit`.

## Goal

Primitives should be implementation details that can be assembled into
reusable components. A component is authored once in its own local coordinate
system and can then be instantiated, transformed, and composed into larger
components.

The intended progression is:

```text
primitive -> wheel/bumper/door -> car/truck/tractor
```

## Definitions, instances, and placement

The design separates three operations:

1. A definition describes how to construct a component.
2. An instance represents one use of that component.
3. Adding the instance expands it into ordinary model parts.

Illustrative syntax:

```forth
: wheel
  cylinder
    0 0 0 position
    0.6 0.2 0.6 scale
  add
;

component wheel
```

The existing `: name ... ;` definition syntax remains the body-construction
mechanism. `component wheel` registers that definition as instantiable
geometry. The component body is authored around its local origin and does not
add parts to the final model merely because it was registered.

An instance is placed using postfix operations:

```forth
wheel
2 0 1 position
0 0 90 rotation
1 1 1 scale
add
```

The intended stack effects are:

```text
position  ( target x y z -- target )
rotation  ( target x y z -- target )
scale     ( target x y z -- target )
pivot     ( target x y z -- target )
add       ( part -- ) or ( component -- )
```

Here `target` is either an unfinished part or a component instance. The same
transform words therefore apply to both without requiring a group wrapper.
`add` commits the current construct. For a part it appends one part; for a
component instance it evaluates the component body under the instance
transform and appends all generated parts.

## Composition

Components can contain other components:

```forth
: car
  wheel
  2 0 1 position
  add

  wheel
  -2 0 1 position
  add

  cube
    0 1 0 position
    3 1 2 scale
  add
;

component car

car
1.5 1.5 1.5 scale
add
```

Component transforms compose with the local transforms of the parts they
emit. The initial implementation may flatten the result into the existing
`ModelDocument` part list:

```text
instance transform × component-local transform × part-local transform
```

This keeps the renderer and exported model representation simple while still
providing reusable assemblies.

## Model and interpreter boundaries

The first implementation should not introduce a full polymorphic scene graph.
The interpreter can represent component instances as a temporary evaluation
value, expand them during `add`, and continue producing the existing flat
`Part` objects. The model layer remains independent of raylib.

Groups remain useful for organization, selection, and inspection, but placing
a component must not require putting it in a group. Group transforms and
persistent group nodes are separate future features.

Component expansion must preserve the existing guarantees:

- complete-file evaluation remains atomic;
- the last valid model remains unchanged after failure;
- component calls and nesting use existing call-depth and instruction limits;
- expanded parts count against the model part limit;
- generated names and group paths remain deterministic;
- stable part IDs are assigned when expanded parts are committed.

## Follow-up features

The initial component design can start with fixed-size components. Later work
can add component parameters and local values for dimensions such as wheel
radius, tire width, or bumper length. Project-relative imports can provide
shared component libraries after the in-file composition model is stable.

The implementation uses a temporary component instance value and flattens
expanded parts into the existing model document during `add`. Component
transforms compose deterministically with local transforms, nested component
expansion counts against call depth and part limits, and failures preserve the
previous document. It does not include constructive solid geometry, arbitrary
mesh editing, persistent scene-graph export, or a separate `place` word.
