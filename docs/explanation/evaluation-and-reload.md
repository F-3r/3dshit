# Evaluation is atomic

3dshit evaluates a complete source snapshot into a candidate model. The
candidate is validated before it becomes visible. If any part of tokenization,
interpretation, import loading, or validation fails, the candidate is discarded
and the last valid model remains available.

This behavior matters most during live editing: an incomplete save can produce
an error without replacing a working asset. It also makes `inspect --json`
safe for automation because a failed result cannot contain a partially updated
model.

The live watcher coalesces pending saves and applies only the newest successful
evaluation. Imported dependencies participate in the same transaction.

Try this behavior with
[`../examples/live-reload/live-reload-signal.3dshit`](../examples/live-reload/live-reload-signal.3dshit):
change a constant while the viewport is running, then save the file.
