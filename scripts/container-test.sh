#!/bin/sh
set -eu

if [ "$(uname -s)" != Linux ]; then
    echo "error: container-test.sh must run in the Linux container" >&2
    exit 1
fi

case "$(uname -m)" in
    aarch64|arm64) ;;
    *)
        echo "error: expected Linux ARM64, got $(uname -m)" >&2
        exit 1
        ;;
esac

mkdir -p test-results
rm -f test-results/hello.png test-results/adversarial-showcase.png \
    test-results/adversarial-showcase.inspect.json test-results/fuzz-seed.png \
    test-results/fuzz-seed.inspect.json test-results/complex-repeat.png \
    test-results/complex-repeat.inspect.json test-results/complex-repeat.log \
    test-results/material-lighting.png test-results/material-lighting.inspect.json \
    test-results/reference-tour.png test-results/reference-tour.inspect.json \
    test-results/package-smoke.png test-results/package-smoke.inspect.json \
    test-results/png-output-contract.png \
    test-results/png-output-contract.inspect.json \
    test-results/package-linux-tz-a.tar.gz test-results/package-linux-tz-b.tar.gz \
    test-results/reproducible-build.png \
    test-results/reproducible-build.inspect.json \
    test-results/primitive-gallery.png \
    test-results/primitive-gallery.inspect.json \
    test-results/component-showcase.png \
    test-results/component-showcase.inspect.json \
    test-results/transparency-study.png \
    test-results/transparency-study.inspect.json \
    test-results/stylized-recipes.png \
    test-results/stylized-recipes.inspect.json
mkdir -p test-results/capture-turntable
rm -f test-results/capture-turntable/capture-000.png \
    test-results/capture-turntable/capture-001.png \
    test-results/capture-turntable/capture-002.png \
    test-results/capture-turntable/manifest.json \
    test-results/capture-turntable.inspect.json \
    test-results/capture-turntable.png

make test-core
make test-adversarial
make test-fuzz
make test-cli
# A POSIX TZ string keeps this check independent of the container's zoneinfo;
# the package script must produce the same archive in two local timezones.
TZ=UTC0 ./scripts/package-release.sh linux test-results/package-linux-tz-a.tar.gz
TZ=UTC+12 ./scripts/package-release.sh linux test-results/package-linux-tz-b.tar.gz
cmp -s test-results/package-linux-tz-a.tar.gz \
    test-results/package-linux-tz-b.tar.gz || {
    echo "error: Linux package differs across timezones" >&2
    exit 1
}
RELEASE_VERIFY_WORKDIR=test-results \
    ./scripts/verify-release-package.sh test-results/package-linux-tz-a.tar.gz
test -s test-results/package-smoke.png || {
    echo "error: expected non-empty test-results/package-smoke.png" >&2
    exit 1
}
test -s test-results/package-smoke.inspect.json || {
    echo "error: expected non-empty package smoke inspection" >&2
    exit 1
}
grep -F '"ok":true' test-results/package-smoke.inspect.json >/dev/null
grep -F '"partCount":3' test-results/package-smoke.inspect.json >/dev/null
grep -F '"diagnostics":[]' test-results/package-smoke.inspect.json >/dev/null
xvfb-run -a -s "-screen 0 1440x1000x24" \
    ./build/linux/3dshit render docs/examples/basics/hello.3dshit \
    --output test-results/hello.png

xvfb-run -a -s "-screen 0 1440x1000x24" \
    ./build/linux/3dshit render development/verification/adversarial-showcase.3dshit \
    --output test-results/adversarial-showcase.png
./build/linux/3dshit inspect development/verification/adversarial-showcase.3dshit --json \
    > test-results/adversarial-showcase.inspect.json

xvfb-run -a -s "-screen 0 1440x1000x24" \
    ./build/linux/3dshit render development/verification/fuzz-seed.3dshit \
    --output test-results/fuzz-seed.png
./build/linux/3dshit inspect development/verification/fuzz-seed.3dshit --json \
    > test-results/fuzz-seed.inspect.json

xvfb-run -a -s "-screen 0 1440x1000x24" \
    ./build/linux/3dshit render development/verification/complex-repeat.3dshit \
    --output test-results/complex-repeat.png > test-results/complex-repeat.log 2>&1
./build/linux/3dshit inspect development/verification/complex-repeat.3dshit --json \
    > test-results/complex-repeat.inspect.json

xvfb-run -a -s "-screen 0 1440x1000x24" \
    ./build/linux/3dshit render development/verification/material-lighting.3dshit \
    --output test-results/material-lighting.png
./build/linux/3dshit inspect development/verification/material-lighting.3dshit --json \
    > test-results/material-lighting.inspect.json

xvfb-run -a -s "-screen 0 1440x1000x24" \
    ./build/linux/3dshit render development/verification/reference-tour.3dshit \
    --output test-results/reference-tour.png
./build/linux/3dshit inspect development/verification/reference-tour.3dshit --json \
    > test-results/reference-tour.inspect.json

xvfb-run -a -s "-screen 0 1440x1000x24" \
    ./build/linux/3dshit render development/verification/png-output-contract.3dshit \
    --output test-results/png-output-contract.png \
    --width 640 --height 360
./build/linux/3dshit inspect development/verification/png-output-contract.3dshit --json \
    > test-results/png-output-contract.inspect.json

xvfb-run -a -s "-screen 0 1440x1000x24" \
    ./build/linux/3dshit render development/verification/reproducible-build.3dshit \
    --output test-results/reproducible-build.png
./build/linux/3dshit inspect development/verification/reproducible-build.3dshit --json \
    > test-results/reproducible-build.inspect.json

xvfb-run -a -s "-screen 0 1440x1000x24" \
    ./build/linux/3dshit render development/verification/primitive-gallery.3dshit \
    --output test-results/primitive-gallery.png
./build/linux/3dshit inspect development/verification/primitive-gallery.3dshit --json \
    > test-results/primitive-gallery.inspect.json

xvfb-run -a -s "-screen 0 1440x1000x24" \
    ./build/linux/3dshit render development/verification/component-showcase.3dshit \
    --output test-results/component-showcase.png
./build/linux/3dshit inspect development/verification/component-showcase.3dshit --json \
    > test-results/component-showcase.inspect.json

xvfb-run -a -s "-screen 0 1440x1000x24" \
    ./build/linux/3dshit render development/verification/transparency-study.3dshit \
    --output test-results/transparency-study.png --transparent
./build/linux/3dshit inspect development/verification/transparency-study.3dshit --json \
    > test-results/transparency-study.inspect.json

xvfb-run -a -s "-screen 0 1440x1000x24" \
    ./build/linux/3dshit render development/verification/stylized-recipes.3dshit \
    --output test-results/stylized-recipes.png
./build/linux/3dshit inspect development/verification/stylized-recipes.3dshit --json \
    > test-results/stylized-recipes.inspect.json

xvfb-run -a -s "-screen 0 1440x1000x24" \
    ./build/linux/3dshit render development/verification/capture-turntable.3dshit \
    --output test-results/capture-turntable.png \
    --captures-dir test-results/capture-turntable
./build/linux/3dshit inspect development/verification/capture-turntable.3dshit --json \
    > test-results/capture-turntable.inspect.json

test -s test-results/hello.png || {
    echo "error: expected non-empty test-results/hello.png" >&2
    exit 1
}
test -s test-results/adversarial-showcase.png || {
    echo "error: expected non-empty test-results/adversarial-showcase.png" >&2
    exit 1
}
test -s test-results/adversarial-showcase.inspect.json || {
    echo "error: expected non-empty adversarial inspection" >&2
    exit 1
}
test -s test-results/fuzz-seed.png || {
    echo "error: expected non-empty test-results/fuzz-seed.png" >&2
    exit 1
}
test -s test-results/fuzz-seed.inspect.json || {
    echo "error: expected non-empty fuzz-seed inspection" >&2
    exit 1
}
test -s test-results/complex-repeat.png || {
    echo "error: expected non-empty test-results/complex-repeat.png" >&2
    exit 1
}
test -s test-results/complex-repeat.inspect.json || {
    echo "error: expected non-empty complex-repeat inspection" >&2
    exit 1
}
test -s test-results/complex-repeat.log || {
    echo "error: expected non-empty complex-repeat renderer log" >&2
    exit 1
}
test -s test-results/material-lighting.png || {
    echo "error: expected non-empty test-results/material-lighting.png" >&2
    exit 1
}
test -s test-results/material-lighting.inspect.json || {
    echo "error: expected non-empty material-lighting inspection" >&2
    exit 1
}
test -s test-results/reference-tour.png || {
    echo "error: expected non-empty test-results/reference-tour.png" >&2
    exit 1
}
test -s test-results/reference-tour.inspect.json || {
    echo "error: expected non-empty reference-tour inspection" >&2
    exit 1
}
test -s test-results/png-output-contract.png || {
    echo "error: expected non-empty test-results/png-output-contract.png" >&2
    exit 1
}
if ! png_dimensions=$(ffprobe -v error -select_streams v:0 \
    -show_entries stream=width,height -of csv=p=0 \
    test-results/png-output-contract.png); then
    echo "error: png-output-contract.png is not a valid readable PNG" >&2
    exit 1
fi
test "$png_dimensions" = '640,360' || {
    echo "error: png-output-contract.png has dimensions $png_dimensions, expected 640,360" >&2
    exit 1
}
test -s test-results/png-output-contract.inspect.json || {
    echo "error: expected non-empty PNG output-contract inspection" >&2
    exit 1
}
test -s test-results/reproducible-build.png || {
    echo "error: expected non-empty reproducible-build.png" >&2
    exit 1
}
test -s test-results/reproducible-build.inspect.json || {
    echo "error: expected non-empty reproducible-build inspection" >&2
    exit 1
}
for artifact in primitive-gallery component-showcase transparency-study stylized-recipes capture-turntable; do
    test -s "test-results/$artifact.png" || {
        echo "error: expected non-empty test-results/$artifact.png" >&2
        exit 1
    }
    test -s "test-results/$artifact.inspect.json" || {
        echo "error: expected non-empty $artifact inspection" >&2
        exit 1
    }
done
for artifact in capture-000.png capture-001.png capture-002.png manifest.json; do
    test -s "test-results/capture-turntable/$artifact" || {
        echo "error: expected capture-turntable/$artifact" >&2
        exit 1
    }
done
grep -F '"primitive":"torus"' test-results/primitive-gallery.inspect.json >/dev/null
grep -F '"primitive":"rounded-box"' test-results/primitive-gallery.inspect.json >/dev/null
grep -F '"partCount":13' test-results/primitive-gallery.inspect.json >/dev/null
grep -F '"partCount":9' test-results/component-showcase.inspect.json >/dev/null
grep -F '"blend":"alpha-blend"' test-results/transparency-study.inspect.json >/dev/null
grep -F '"opacity":0.379999995' test-results/transparency-study.inspect.json >/dev/null
grep -F '"primitive":"torus"' test-results/stylized-recipes.inspect.json >/dev/null
grep -F '"blend":"alpha-blend"' test-results/stylized-recipes.inspect.json >/dev/null
grep -F '"captures":[{"index":0,"parts":2' \
    test-results/capture-turntable.inspect.json >/dev/null
for index in 1 2; do
    grep -F "\"index\":$index,\"parts\":2" \
        test-results/capture-turntable.inspect.json >/dev/null
done
grep -F '"ok":true' test-results/fuzz-seed.inspect.json >/dev/null
grep -F '"cameraMode":"fixed-orthographic"' \
    test-results/fuzz-seed.inspect.json >/dev/null
grep -F '"partCount":12' test-results/fuzz-seed.inspect.json >/dev/null
grep -F '"groupPath":["seed-platform"]' \
    test-results/fuzz-seed.inspect.json >/dev/null
grep -F '"diagnostics":[]' test-results/fuzz-seed.inspect.json >/dev/null
grep -F '"ok":true' test-results/complex-repeat.inspect.json >/dev/null
grep -F '"cameraMode":"fixed-orthographic"' \
    test-results/complex-repeat.inspect.json >/dev/null
grep -F '"partCount":260' test-results/complex-repeat.inspect.json >/dev/null
grep -F '"groupPath":["repeat-run"]' \
    test-results/complex-repeat.inspect.json >/dev/null
grep -F '"diagnostics":[]' test-results/complex-repeat.inspect.json >/dev/null
grep -F 'RENDER: primitive mesh cache ready (11 reusable meshes, shared forward shader ready)' \
    test-results/complex-repeat.log >/dev/null
grep -F 'shared forward shader ready' test-results/complex-repeat.log >/dev/null
grep -F '"material":{"default":{"metallic":0,"roughness":0.5,"specular":0.25,"opacity":1},"perPartOverrides":[{"partId":2,"style":{"metallic":0.800000012,"roughness":0.200000003,"specular":0.449999988,"opacity":1}},{"partId":3,"style":{"metallic":0.0500000007,"roughness":0.75,"specular":0.200000003,"opacity":1}},{"partId":4,"style":{"metallic":0.349999994,"roughness":0.300000012,"specular":0.899999976,"opacity":1}}]}' \
    test-results/material-lighting.inspect.json >/dev/null
grep -F '"cameraMode":"fixed-orthographic"' \
    test-results/material-lighting.inspect.json >/dev/null
grep -F '"partCount":6' test-results/material-lighting.inspect.json >/dev/null
grep -F '"diagnostics":[]' test-results/material-lighting.inspect.json >/dev/null
grep -F '"ok":true' test-results/reference-tour.inspect.json >/dev/null
grep -F '"partCount":4' test-results/reference-tour.inspect.json >/dev/null
grep -F '"diagnostics":[]' test-results/reference-tour.inspect.json >/dev/null
grep -F '"ok":true' test-results/png-output-contract.inspect.json >/dev/null
grep -F '"cameraMode":"fixed-orthographic"' \
    test-results/png-output-contract.inspect.json >/dev/null
grep -F '"partCount":3' test-results/png-output-contract.inspect.json >/dev/null
grep -F '"diagnostics":[]' test-results/png-output-contract.inspect.json >/dev/null
grep -F '"ok":true' test-results/reproducible-build.inspect.json >/dev/null
grep -F '"cameraMode":"fixed-orthographic"' \
    test-results/reproducible-build.inspect.json >/dev/null
grep -F '"partCount":3' test-results/reproducible-build.inspect.json >/dev/null
grep -F '"diagnostics":[]' test-results/reproducible-build.inspect.json >/dev/null
upload_count=$(grep -c 'RENDER: primitive mesh upload (' \
    test-results/complex-repeat.log || true)
unload_count=$(grep -c 'RENDER: primitive mesh unload (' \
    test-results/complex-repeat.log || true)
test "$upload_count" -eq 11 || {
    echo "error: expected eleven primitive mesh uploads, got $upload_count" >&2
    exit 1
}
test "$unload_count" -eq 11 || {
    echo "error: expected eleven primitive mesh unloads, got $unload_count" >&2
    exit 1
}

# Capture the same cylinder with no local illumination, a light outside its
# range, then a second light within range. This also checks capture isolation.
mkdir -p test-results/point-captures
cat >test-results/point-check.3dshit <<'EOF_SCENE'
3dshit 1
camera-fixed-orthographic
0 0 0 camera-target 30 20 6 camera-orbit 2 camera-zoom
0 light-intensity 0.12 fill-intensity
beveled-cylinder 0.2 corner-radius 4 bevel-segments "#808080" color add
capture
point-light 0 0 2 position 0.5 range add
capture
point-light 0 0 1 position "#ff9030" color 3 intensity 2 range add
capture
EOF_SCENE
xvfb-run -a ./build/linux/3dshit render test-results/point-check.3dshit \
    --transparent --width 192 --height 192 --output test-results/point-check.png \
    --captures-dir test-results/point-captures
cmp test-results/point-captures/capture-000.png test-results/point-captures/capture-001.png
cmp test-results/point-captures/capture-002.png test-results/point-check.png
if cmp -s test-results/point-captures/capture-001.png test-results/point-check.png; then
    echo "error: a nearby point light did not illuminate the cylinder" >&2
    exit 1
fi

./scripts/verify-deterministic-capture.sh ./build/linux/3dshit test-results

echo "headless artifact: test-results/hello.png"
