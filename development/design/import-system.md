# Import system

This document defines the planned import behavior for reusable `.3dshit`
scripts. Imports are source inclusion, not a separate module runtime.

## Syntax

An import takes a string path:

```forth
import "components/car.3dshit"
```

The path is resolved relative to the file containing the import. Imports are
limited to the project tree; they do not access the network or arbitrary host
filesystem paths.

## Source-inclusion semantics

Before interpretation, the root file and its imports are expanded into one
source stream. The included tokens execute in their source order and share the
same definitions, constants, stack, model transaction, diagnostics, and
resource limits as the root file.

Imported component files conventionally contain definitions and component
registrations, but the import mechanism does not introduce a separate
declaration-only language. Any source included by an import has the same
semantics as source written directly at that location.

For example, a root file can include and instantiate a component:

```forth
import "components/car.3dshit"

car add
```

The imported component can use those names normally:

```forth
: car
  cube 0 0 0 position add
  sphere 0 1 0 position add
;
component car
```

## Include-once loading

Each canonical file path is loaded at most once during one complete
evaluation. The root file is considered loaded before processing its imports.
Repeated imports are no-ops and preserve the order of the first inclusion.

This include-once rule also terminates import cycles. For example, if `a.3dshit`
imports `b.3dshit` and `b.3dshit` imports `a.3dshit`, the second load of
`a.3dshit` is skipped. Path normalization must happen before checking the
loaded-file set so that alternate spellings cannot bypass the rule.

The expanded source remains subject to bounded aggregate source, token,
instruction, call-depth, stack, and model limits. Missing files, paths outside
the project tree, and limit failures produce deterministic source-located
diagnostics.

## Names and overrides

Imported definitions share the same word namespace as the root file. Built-in
words remain protected. If a component definition replaces an earlier
component definition, the later definition wins and the evaluator emits a
deterministic warning identifying both source locations.

## Atomic evaluation and live reload

Import expansion and interpretation are part of one complete-file evaluation.
If an import cannot be read or the expanded program fails, the candidate model
is discarded and the last valid model remains visible.

The live watcher tracks the root file and every successfully resolved imported
file. A change to any dependency schedules a new evaluation of the complete
expanded source. Dependency state is replaced only after the evaluation
succeeds.

## Initial scope

The first implementation does not include package registries, network imports,
namespaces, parameterized components, or a separate module cache. It provides
one project-local include mechanism for sharing component scripts and word
definitions.
