# Command-line reference

```text
3dshit live FILE
3dshit inspect FILE [--json]
3dshit render FILE --output OUTPUT.png [--captures-dir DIR] [--width PIXELS] [--height PIXELS] [--transparent]
3dshit --once FILE --screenshot OUTPUT.png [--captures-dir DIR] [--width PIXELS] [--height PIXELS] [--transparent]
```

`live` opens the watched viewport. `inspect` evaluates once and prints
introspection output, metadata, and the model part count. `render` performs a
fixed PNG capture. `--once` is a compatibility spelling for the same capture
operation using `--screenshot` instead of `--output`.

`--captures-dir DIR` writes numbered capture checkpoints and `manifest.json` in
addition to the final output. Checkpoints are written only after the complete
evaluation succeeds.

With `inspect --json`, stdout contains one object with `schemaVersion`,
`languageVersion`, `ok`, `output`, `warnings`, `dependencies`, `cameraMode`,
`lighting`, `material`, `model`, and `diagnostics`. Diagnostics include a
source line, column, and message. `model`, `cameraMode`, and `lighting` are
null after a failed atomic evaluation; `languageVersion` is null only when
language selection fails.

`render` requires a lowercase `.png` output path. Width and height default to
the application dimensions and must be integers from 16 through 4096.
`--transparent` preserves transparent background pixels. PNG is the supported
export format; model interchange formats are not currently provided.

Exit status `0` means success, `1` means file I/O, evaluation, validation,
render initialization, or export failure, and `2` means invalid command syntax
or option values.

See the [output reference](output.md) for PNG details and the
[language reference](language.md) for source semantics and limits.
