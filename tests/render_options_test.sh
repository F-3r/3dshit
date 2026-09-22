#!/bin/sh
set -eu

binary=${1:-./build/linux/3dshit}
for command in xvfb-run ffmpeg ffprobe od; do
    command -v "$command" >/dev/null 2>&1 || {
        echo "error: $command is required for render option tests" >&2
        exit 1
    }
done

work=$(mktemp -d)
output="$work/output"
trap 'rm -rf "$work"' EXIT HUP INT TERM

if "$binary" render docs/examples/basics/hello.3dshit --output "$output.png" --width 15 \
    >"$output" 2>&1; then
    echo "error: a width below the configured bound unexpectedly succeeded" >&2
    exit 1
fi
grep -F '3dshit: --width expects an integer in [16,4096]' "$output" >/dev/null

if "$binary" render docs/examples/basics/hello.3dshit --output "$output.png" --height 4097 \
    >"$output" 2>&1; then
    echo "error: a height above the configured bound unexpectedly succeeded" >&2
    exit 1
fi
grep -F '3dshit: --height expects an integer in [16,4096]' "$output" >/dev/null

if "$binary" render docs/examples/basics/hello.3dshit --output "$output.png" --unknown \
    >"$output" 2>&1; then
    echo "error: an unknown render option unexpectedly succeeded" >&2
    exit 1
fi
grep -F "3dshit: unknown render option '--unknown'" "$output" >/dev/null

if "$binary" render docs/examples/basics/hello.3dshit --width 640 >"$output" 2>&1; then
    echo "error: render without --output unexpectedly succeeded" >&2
    exit 1
fi
grep -F '3dshit: render requires --output OUTPUT.png' "$output" >/dev/null

capture() {
    LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a -s '-screen 0 1440x1000x24' "$binary" "$@"
}

check_transparent_png() {
    image=$1
    dimensions=$(ffprobe -v error -select_streams v:0 \
        -show_entries stream=width,height -of csv=p=0 "$image")
    test "$dimensions" = '320,200' || {
        echo "error: $image has dimensions $dimensions, expected 320,200" >&2
        exit 1
    }
    ffmpeg -y -v error -i "$image" -f rawvideo -pix_fmt rgba "$work/pixels.rgba"
    od -An -v -tu1 "$work/pixels.rgba" | awk '
      { for (i=1; i<=NF; ++i) {
          ++n;
          if (n % 4 == 0) { if ($i == 0) zero=1; else nonzero=1 }
        } }
      END { exit !(n == 320*200*4 && zero && nonzero) }
    ' || {
        echo "error: $image does not contain both transparent background and visible model" >&2
        exit 1
    }
}

check_straight_alpha_png() {
    image=$1
    ffmpeg -y -v error -i "$image" -f rawvideo -pix_fmt rgba "$work/pixels.rgba"
    od -An -v -tu1 "$work/pixels.rgba" | awk '
      { for (i=1; i+3<=NF; i+=4) {
          r=$i; g=$(i+1); b=$(i+2); a=$(i+3)
          if (a > 0 && a < 255) {
            partial=1
            if (r > a && r > g*2 && r > b*2) straight=1
          }
        } }
      END { exit !(partial && straight) }
    ' || {
        echo "error: $image lacks correctly colored straight-alpha translucent RGB" >&2
        exit 1
    }
}

capture render docs/examples/basics/hello.3dshit --output "$work/render.png" \
    --width 320 --height 200 --transparent
check_transparent_png "$work/render.png"

# The compatibility --once spelling accepts the same capture controls.
capture --once docs/examples/basics/hello.3dshit --screenshot "$work/once.png" \
    --width 320 --height 200 --transparent
check_transparent_png "$work/once.png"

cat >"$work/straight-alpha.3dshit" <<'EOF'
3dshit 1
camera-fixed-orthographic
sphere "#ff4020" color 0.35 opacity alpha-blend add
EOF
capture render "$work/straight-alpha.3dshit" --output "$work/straight-alpha.png" \
    --width 320 --height 200 --transparent
check_straight_alpha_png "$work/straight-alpha.png"

echo "render option validation and capture test passed"
