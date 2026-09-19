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
rm -f test-results/hello.png

make test-core
make test-cli
xvfb-run -a -s "-screen 0 1440x1000x24" \
    ./build/linux/3dshit render examples/hello.3dshit \
    --output test-results/hello.png

test -s test-results/hello.png || {
    echo "error: expected non-empty test-results/hello.png" >&2
    exit 1
}

./scripts/verify-deterministic-capture.sh ./build/linux/3dshit test-results

echo "headless artifact: test-results/hello.png"
