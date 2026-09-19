# 3dshit

`3dshit` is a C++20, raylib-based low-poly live-coding environment. The build is intentionally dependency-conscious: application builds never contact the network and do not use npm, Cargo, Conan, vcpkg, Homebrew, or another package manager.

## Live workflow

Start a viewport with a `.3dshit` source file:

```sh
./build/mac/3dshit live examples/hello.3dshit
```

Edit and save the file from any text editor or coding agent. Every observed content or replacement-save change is read and evaluated immediately, without a debounce timer. A successful complete-file evaluation atomically replaces the rendered model. Parse, evaluation, or validation failures appear in the viewport while the last valid model remains visible.

The initial language supports `cube`, `wedge`, `cylinder`, `cone`, `sphere`, and `plane`, followed by postfix modifiers and `add`:

```forth
begin
cube "body" name 0 0.5 0 position 2 1 3 scale "#d97706" color add
commit
```

Rotation is expressed in degrees with `x y z rotation`. Colors may be `"#RRGGBB"`, `"#RRGGBBAA"`, or numeric RGB channels in the range 0 through 1.

## Source and vendored dependency layout

The build expects application sources in `src/*.cpp`, public headers in `include/`, and core test sources in `tests/core/*.cpp`. It expects a complete, pinned raylib source release at `vendor/raylib`; in particular, `vendor/raylib/src/raylib.h` and raylib's C source files must be present. Commit that directory to the repository together with the upstream version, license, source URL, and checksum. Normal `make` and container test runs neither download nor update raylib.

## Native macOS build

Install Apple's Command Line Tools, then run:

```sh
make mac
./build/mac/3dshit live examples/hello.3dshit
```

The target uses Apple Clang through `xcrun`, compiles as C++20, and links the Cocoa, CoreVideo, IOKit, GLUT, and OpenGL system frameworks. It does not require Homebrew.

## Linux ARM64 container

The Dockerfile targets Linux ARM64 and contains Clang, Make, X11/Mesa development libraries, and Xvfb. Package installation happens only while creating the toolchain image; the project build itself uses the checked-in raylib tree. The final test stage runs as the unprivileged `runner` user (UID/GID 10001).

Build the dependency-bearing toolchain when it needs refreshing. This is the only container step that requires network access:

```sh
docker buildx build --platform linux/arm64 \
  -f Dockerfile.toolchain \
  -t 3dshit-toolchain:local --load .
```

The application image is separate from the toolchain image, so project builds never execute `apt` and can be forced offline even when source or build files change:

```sh
docker buildx build --platform linux/arm64 \
  --network=none \
  -t 3dshit-test:local --load .
```

Run the headless test with no network, no Linux capabilities, no privilege escalation, a read-only root filesystem, and a writable artifact mount:

```sh
mkdir -p test-results
docker run --rm \
  --platform linux/arm64 \
  --network=none \
  --cap-drop=ALL \
  --security-opt=no-new-privileges \
  --read-only \
  --tmpfs /tmp:rw,noexec,nosuid,size=256m \
  --mount type=bind,src="$(pwd)/test-results",dst=/workspace/test-results \
  3dshit-test:local
```

The smoke test runs core tests, renders `examples/hello.3dshit` under Xvfb, and writes `test-results/hello.png` on the host. The image's default command is `scripts/container-test.sh`.

## Make targets

- `make mac` builds `build/mac/3dshit` with Apple Clang and macOS frameworks.
- `make linux` builds `build/linux/3dshit` with Clang and X11/OpenGL libraries.
- `make test-core` builds and runs the platform-independent C++ core tests natively on macOS or Linux, without linking raylib.
- `make test-headless` builds and renders the example under Xvfb on Linux.
- `make clean` removes `build/` and `test-results/`.

For a direct in-container invocation, `make test-headless` and `./scripts/container-test.sh` use the same Xvfb display geometry and artifact path.
