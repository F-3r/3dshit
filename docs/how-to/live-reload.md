# Live-reload a model

Use `live` when you want the viewport to watch a source file while you edit it.

```sh
./build/mac/3dshit live docs/examples/live-reload/live-reload-signal.3dshit
```

Change `signal-color` or `signal-height` in the example and save the file. The
new source is evaluated as a complete transaction. A successful evaluation
replaces the displayed model; a parse, runtime, validation, or file-read error
keeps the last valid model visible and reports the failure in the viewport.

The watcher also follows project-relative imported files. Saving an imported
component schedules a new evaluation of the root source.

The viewport supports mouse orbit and wheel zoom. Click a part to inspect it;
Shift-click selects the innermost group containing the part.
