#!/bin/sh
set -eu

fail() { echo "error: $*" >&2; exit 1; }
need() { command -v "$1" >/dev/null 2>&1 || fail "required command not found: $1"; }

[ "$(uname -s)" = Linux ] || fail "verification requires the pinned Linux container"
case "$(uname -m)" in aarch64|arm64) ;; *) fail "expected Linux ARM64" ;; esac

binary=${1:-./build/linux/3dshit}
artifact_dir=${2:-test-results}
[ -x "$binary" ] || fail "binary is not executable: $binary"
for command in xvfb-run ffmpeg clang++ cmp sha256sum awk grep od; do need "$command"; done

mkdir -p "$artifact_dir"
work=$(mktemp -d "$artifact_dir/.deterministic-capture.XXXXXX")
trap 'rm -rf "$work"' EXIT HUP INT TERM
output="$artifact_dir/deterministic-capture.png"
first="$work/first.png"
log1="$work/run-1.log"
log2="$work/run-2.log"
inspect="$artifact_dir/deterministic-capture.inspect.json"
run_log="$artifact_dir/deterministic-capture.log"
hashes="$artifact_dir/deterministic-capture.sha256"

clang++ -std=c++20 -Wall -Wextra -Wpedantic scripts/check-png.cpp -o "$work/check-png"

# Source failures must happen before GLFW is touched, even without DISPLAY.
printf 'not-a-word\n' > "$work/invalid.3dshit"
if DISPLAY= "$binary" render "$work/invalid.3dshit" --output "$output" >"$work/invalid.log" 2>&1; then
    fail "invalid source unexpectedly succeeded"
fi
grep -F 'CAPTURE: source evaluation failed:' "$work/invalid.log" >/dev/null
! grep -E 'GLFW|DISPLAY|X11' "$work/invalid.log" >/dev/null || fail "invalid source initialized graphics"
if DISPLAY= "$binary" render "$work/missing.3dshit" --output "$output" >"$work/missing.log" 2>&1; then
    fail "missing source unexpectedly succeeded"
fi
grep -F 'CAPTURE: cannot read source:' "$work/missing.log" >/dev/null
! grep -E 'GLFW|DISPLAY|X11' "$work/missing.log" >/dev/null || fail "missing source initialized graphics"

mkdir "$work/failure.png"
if LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a -s '-screen 0 1440x1000x24' \
    "$binary" render development/verification/deterministic-capture.3dshit \
    --output "$work/failure.png" >"$work/failure.log" 2>&1; then
    fail "failed output unexpectedly returned success"
fi
grep -F 'CAPTURE: export failed:' "$work/failure.log" >/dev/null

run_capture() {
    destination=$1
    log=$2
    LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a -s '-screen 0 1440x1000x24' \
        "$binary" render development/verification/deterministic-capture.3dshit \
        --output "$destination" >"$log" 2>&1
    grep -Ei 'llvmpipe|softpipe|software rasterizer' "$log" >/dev/null || \
        fail "capture did not report an authoritative software renderer"
    [ "$(grep -c '^CAPTURE: deterministic frame 1/2$' "$log")" -eq 1 ] || fail "frame 1 log mismatch"
    [ "$(grep -c '^CAPTURE: deterministic frame 2/2$' "$log")" -eq 1 ] || fail "frame 2 log mismatch"
    [ "$(grep -c '^CAPTURE: export succeeded:' "$log")" -eq 1 ] || fail "export log mismatch"
    awk '
      /^CAPTURE: source read$/ { a=NR }
      /^CAPTURE: source evaluated \(5 parts\)$/ { b=NR }
      /^CAPTURE: deterministic frame 1\/2$/ { c=NR }
      /^CAPTURE: deterministic frame 2\/2$/ { d=NR }
      /^CAPTURE: export succeeded:/ { e=NR }
      END { exit !(a && a<b && b<c && c<d && d<e) }
    ' "$log" || fail "capture log order mismatch"
}

run_capture "$output" "$log1"
cp "$output" "$first"
printf 'must be overwritten\n' > "$output"
run_capture "$output" "$log2"
cmp "$first" "$output" || fail "two captures differ byte-for-byte"

"$work/check-png" "$output" > "$work/png.log"
ffmpeg -v error -i "$output" -f rawvideo -pix_fmt rgba "$work/pixels.rgba"
od -An -v -tu1 "$work/pixels.rgba" | awk '
  { for (i=1; i<=NF; ++i) { ++n; if (n % 4 == 0 && $i != 255) exit 1 } }
  END { exit !(n == 1280*720*4) }
' || fail "decoded PNG contains a non-opaque alpha channel"

"$binary" inspect development/verification/deterministic-capture.3dshit --json > "$inspect"
grep -F '"cameraMode":"fixed-perspective"' "$inspect" >/dev/null
grep -F '"partCount":5' "$inspect" >/dev/null
for name in ground center left right top; do grep -F "\"name\":\"$name\"" "$inspect" >/dev/null; done
grep -F '"diagnostics":[]' "$inspect" >/dev/null
grep -F '"position":[0,-0.560000002,0]' "$inspect" >/dev/null
grep -F '"color":[0.960784316,0.619607866,0.0431372561,1]' "$inspect" >/dev/null

cp "$log2" "$run_log"
{
    sha256sum "$output"
    sha256sum "$inspect"
    printf 'run-1  '; sha256sum "$first" | awk '{print $1}'
    printf 'run-2  '; sha256sum "$output" | awk '{print $1}'
} > "$hashes"

echo "deterministic capture verified:"
cat "$work/png.log"
echo "PNG: decoded alpha is uniformly 255"
echo "PNG: two runs byte-identical and overwrite succeeded"
cat "$hashes"
