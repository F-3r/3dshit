#!/bin/sh
set -eu

if [ "$#" -lt 2 ]; then
    echo "usage: $0 SECONDS COMMAND [ARGUMENT ...]" >&2
    exit 2
fi

seconds=$1
shift
case "$seconds" in
    ''|*[!0-9]*)
        echo "error: timeout must be a non-negative integer" >&2
        exit 2
        ;;
esac

marker=${TMPDIR:-/tmp}/3dshit-timeout.$$
timer=
cleanup() {
    if [ -n "$timer" ]; then
        kill "$timer" 2>/dev/null || true
    fi
    rm -f "$marker"
}
trap cleanup EXIT HUP INT TERM

"$@" &
child=$!
(
    sleep "$seconds"
    if kill -0 "$child" 2>/dev/null; then
        : > "$marker"
        kill -KILL "$child" 2>/dev/null || true
    fi
) &
timer=$!

set +e
wait "$child"
status=$?
set -e

if [ -f "$marker" ]; then
    echo "error: command exceeded ${seconds}s timeout" >&2
    exit 124
fi
exit "$status"
