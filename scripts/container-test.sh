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
    test-results/adversarial-showcase.inspect.json

make test-core
make test-adversarial
make test-cli
xvfb-run -a -s "-screen 0 1440x1000x24" \
    ./build/linux/3dshit render examples/hello.3dshit \
    --output test-results/hello.png

xvfb-run -a -s "-screen 0 1440x1000x24" \
    ./build/linux/3dshit render examples/adversarial-showcase.3dshit \
    --output test-results/adversarial-showcase.png
./build/linux/3dshit inspect examples/adversarial-showcase.3dshit --json \
    > test-results/adversarial-showcase.inspect.json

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

./scripts/verify-deterministic-capture.sh ./build/linux/3dshit test-results

echo "headless artifact: test-results/hello.png"
