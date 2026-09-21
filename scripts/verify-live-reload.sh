#!/bin/sh
set -eu

if [ "$#" -ne 1 ]; then
    echo "usage: $0 OUTPUT_DIRECTORY" >&2
    exit 2
fi
if [ "$(uname -s)" != Linux ]; then
    echo "error: live-reload verification must run in the Linux container" >&2
    exit 1
fi
case "$(uname -m)" in
    aarch64|arm64) ;;
    *) echo "error: expected Linux ARM64, got $(uname -m)" >&2; exit 1 ;;
esac

output_dir=$1
display=:99
source_file=/tmp/3dshit-live-reload.3dshit
replacement=/tmp/3dshit-live-reload.next.3dshit
mkdir -p "$output_dir"
cp docs/examples/live-reload/live-reload-signal.3dshit "$source_file"

Xvfb "$display" -screen 0 1280x720x24 -nolisten tcp >/tmp/3dshit-xvfb.log 2>&1 &
xvfb_pid=$!
app_pid=
edit_pid=
cleanup() {
    if [ -n "$edit_pid" ]; then
        wait "$edit_pid" 2>/dev/null || true
    fi
    if [ -n "$app_pid" ]; then
        kill "$app_pid" 2>/dev/null || true
        wait "$app_pid" 2>/dev/null || true
    fi
    kill "$xvfb_pid" 2>/dev/null || true
    wait "$xvfb_pid" 2>/dev/null || true
}
trap cleanup EXIT INT TERM

export DISPLAY="$display"
sleep 1
./build/linux/3dshit live "$source_file" >"$output_dir/live-reload.log" 2>&1 &
app_pid=$!
sleep 1

# Make a conspicuous, atomic edit while ffmpeg is actively capturing: the blue
# high signal becomes a lower magenta signal. The live process keeps running.
(
    sleep 1
    sed -e 's/#38bdf8/#f43f8c/' -e 's/3.2 constant/1.8 constant/' \
        "$source_file" >"$replacement"
    mv "$replacement" "$source_file"
) &
edit_pid=$!

ffmpeg -y -loglevel error \
    -f x11grab -framerate 30 -video_size 1280x720 -i "$display.0" \
    -t 4 -an -c:v libx264 -preset veryfast -pix_fmt yuv420p \
    "$output_dir/live-reload-signal.mp4"
wait "$edit_pid"
edit_pid=
kill "$app_pid" 2>/dev/null || true
wait "$app_pid" 2>/dev/null || true
app_pid=

./build/linux/3dshit render "$source_file" \
    --output "$output_dir/live-reload-signal-final.png"
./build/linux/3dshit inspect "$source_file" --json \
    >"$output_dir/live-reload-signal-final.inspect.json"
cp "$source_file" "$output_dir/live-reload-signal-final.3dshit"

test -s "$output_dir/live-reload-signal.mp4"
test -s "$output_dir/live-reload-signal-final.png"
test -s "$output_dir/live-reload-signal-final.inspect.json"
grep -q 'generation 1 committed' "$output_dir/live-reload.log"
grep -q 'generation 2 committed' "$output_dir/live-reload.log"

echo "live-reload artifacts: $output_dir"
