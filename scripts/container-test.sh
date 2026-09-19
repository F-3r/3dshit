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
    test-results/reference-tour.png test-results/reference-tour.inspect.json

make test-core
make test-adversarial
make test-fuzz
make test-cli
xvfb-run -a -s "-screen 0 1440x1000x24" \
    ./build/linux/3dshit render examples/hello.3dshit \
    --output test-results/hello.png

xvfb-run -a -s "-screen 0 1440x1000x24" \
    ./build/linux/3dshit render examples/adversarial-showcase.3dshit \
    --output test-results/adversarial-showcase.png
./build/linux/3dshit inspect examples/adversarial-showcase.3dshit --json \
    > test-results/adversarial-showcase.inspect.json

xvfb-run -a -s "-screen 0 1440x1000x24" \
    ./build/linux/3dshit render examples/fuzz-seed.3dshit \
    --output test-results/fuzz-seed.png
./build/linux/3dshit inspect examples/fuzz-seed.3dshit --json \
    > test-results/fuzz-seed.inspect.json

xvfb-run -a -s "-screen 0 1440x1000x24" \
    ./build/linux/3dshit render examples/complex-repeat.3dshit \
    --output test-results/complex-repeat.png > test-results/complex-repeat.log 2>&1
./build/linux/3dshit inspect examples/complex-repeat.3dshit --json \
    > test-results/complex-repeat.inspect.json

xvfb-run -a -s "-screen 0 1440x1000x24" \
    ./build/linux/3dshit render examples/reference-tour.3dshit \
    --output test-results/reference-tour.png
./build/linux/3dshit inspect examples/reference-tour.3dshit --json \
    > test-results/reference-tour.inspect.json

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
test -s test-results/reference-tour.png || {
    echo "error: expected non-empty test-results/reference-tour.png" >&2
    exit 1
}
test -s test-results/reference-tour.inspect.json || {
    echo "error: expected non-empty reference-tour inspection" >&2
    exit 1
}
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
grep -F 'RENDER: primitive mesh cache ready (5 reusable meshes)' \
    test-results/complex-repeat.log >/dev/null
grep -F '"ok":true' test-results/reference-tour.inspect.json >/dev/null
grep -F '"partCount":4' test-results/reference-tour.inspect.json >/dev/null
grep -F '"diagnostics":[]' test-results/reference-tour.inspect.json >/dev/null
upload_count=$(grep -c 'RENDER: primitive mesh upload (' \
    test-results/complex-repeat.log || true)
unload_count=$(grep -c 'RENDER: primitive mesh unload (' \
    test-results/complex-repeat.log || true)
test "$upload_count" -eq 5 || {
    echo "error: expected five primitive mesh uploads, got $upload_count" >&2
    exit 1
}
test "$unload_count" -eq 5 || {
    echo "error: expected five primitive mesh unloads, got $unload_count" >&2
    exit 1
}

./scripts/verify-deterministic-capture.sh ./build/linux/3dshit test-results

echo "headless artifact: test-results/hello.png"
