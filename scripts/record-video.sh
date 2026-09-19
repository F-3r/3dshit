#!/bin/sh
set -eu

if [ "$#" -lt 2 ] || [ "$#" -gt 3 ]; then
    echo "usage: $0 SOURCE.3dshit OUTPUT.mp4 [SECONDS]" >&2
    exit 2
fi

source_file=$1
output_file=$2
duration=${3:-3}
display=:99

case "$duration" in
    *[!0-9]*|'')
        echo "error: SECONDS must be a positive integer" >&2
        exit 2
        ;;
    0)
        echo "error: SECONDS must be greater than zero" >&2
        exit 2
        ;;
esac

if [ ! -f "$source_file" ]; then
    echo "error: source file not found: $source_file" >&2
    exit 2
fi

mkdir -p "$(dirname "$output_file")"

Xvfb "$display" -screen 0 1280x720x24 -nolisten tcp >/tmp/3dshit-xvfb.log 2>&1 &
xvfb_pid=$!
app_pid=
cleanup() {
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
./build/linux/3dshit live "$source_file" >/tmp/3dshit-live.log 2>&1 &
app_pid=$!
sleep 1

ffmpeg -y -loglevel error \
    -f x11grab \
    -framerate 30 \
    -video_size 1280x720 \
    -i "$display.0" \
    -t "$duration" \
    -an \
    -c:v libx264 \
    -preset veryfast \
    -pix_fmt yuv420p \
    "$output_file"

test -s "$output_file" || {
    echo "error: expected non-empty video: $output_file" >&2
    exit 1
}

echo "video artifact: $output_file"
