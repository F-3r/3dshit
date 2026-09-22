# Customize a component with caller-defined constants

A component can expose customization points by reading constants that it does
not define itself. The caller defines those constants before instantiating the
component, then rebinds them before each new instance.

This is the current way to make reusable components configurable. Constants
are shared across one evaluation, and component bodies read their current
values when the component is expanded by `add`.

## Define customization points

Prefix customization names with the component name so they are easy to find
and do not collide with another component:

```forth
: wheel
  torus
    wheel-sides sides
    wheel-rings rings
    wheel-major major-radius
    wheel-tube tube-radius
    wheel-color color
    add
;
component wheel
```

The component does not define `wheel-sides`, `wheel-major`, or the other
customization constants. They are supplied by the importing or calling file.
If a required constant is missing, evaluation fails with the normal unknown
word diagnostic.

## Rebind values between instances

Define the constants, instantiate the component, then rebind them before the
next instance:

```forth
24 constant wheel-sides
12 constant wheel-rings
0.5 constant wheel-major
0.12 constant wheel-tube
"#1f2937" constant wheel-color
wheel -1.5 0.4 0 position add

16 constant wheel-sides
8 constant wheel-rings
0.8 constant wheel-major
0.18 constant wheel-tube
"#cc3333" constant wheel-color
wheel 1.5 0.4 0 position add
```

The first wheel is already expanded into ordinary parts before the second set
of bindings is applied. The second wheel therefore gets its own geometry and
color. Position, rotation, scale, and pivot can be applied to each temporary
component instance before `add`.

## Imported component libraries

Imported components share the caller's definitions and constants. This makes
the same customization pattern work across files. The complete examples are:

- [`customizable-wheel.3dshit`](../examples/components/customizable-wheel.3dshit)
  — one source file with two differently configured wheel instances.
- [`customizable-lanterns.3dshit`](../examples/components/customizable-lanterns.3dshit)
  — an importing file that configures the same component twice.
- [`customizable-lantern.3dshit`](../examples/components/customizable-lantern.3dshit)
  — the imported component library and its customization-point contract.

Because bindings are evaluation-global today, use component-specific names and
rebind every value needed by an instance. Scope blocks are not currently part
of the language.
