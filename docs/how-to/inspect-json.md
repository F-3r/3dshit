# Inspect a model and JSON output

Inspect a source file without opening the viewport:

```sh
./build/mac/3dshit inspect docs/examples/language/introspection.3dshit
```

The `words`, `describe`, and `validate` words write introspection output. Use
`--json` when another tool needs stable structured data:

```sh
./build/mac/3dshit inspect docs/examples/language/introspection.3dshit --json
```

The JSON result includes the selected language version, warnings, imported
dependencies, camera and lighting metadata, the evaluated model, and
source-located diagnostics. A failed atomic evaluation reports no candidate
model, so automation can safely reject the result without accidentally using a
partial asset.

See the [language reference](../reference/language.md) and [CLI
reference](../reference/cli.md) for field and exit-status details.
