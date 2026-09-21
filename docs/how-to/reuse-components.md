# Reuse a component

A component is a named definition that can be instantiated and transformed
before it is added to the model:

```forth
: wheel
  torus
    12 sides
    8 rings
    0.34 major-radius
    0.12 tube-radius
    0 0 90 rotation
    "#1f2937" color
    add
;
component wheel

wheel  -1.5 0.4 0 position add
wheel   1.5 0.4 0 position add
```

Components can contain other components. Imported component files are
project-relative and included once per evaluation. The importing file and its
components share constants and the same atomic evaluation.

This guide covers the user-facing syntax. The complete runnable example is
[`../examples/components/wheels.3dshit`](../examples/components/wheels.3dshit).
