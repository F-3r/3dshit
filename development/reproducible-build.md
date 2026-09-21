# Reproducible builds and provenance

This page is the authoritative build and provenance record for `3dshit`.
Commands assume the repository root. Release builds use only checked-in source
and do not fetch source or run a package manager.

## Project license

The `3dshit` project does not currently declare a project-wide license. Do not
infer a license for the application from raylib's license or redistribute the
application as though it had one. The vendored tree includes raylib's top-level
zlib/libpng license at `vendor/raylib/LICENSE`, as well as notices for embedded
components and resources such as `vendor/raylib/src/external/glfw/LICENSE.md`,
the example resource licenses, and the tool licenses. Those notices remain in
the source tree. The current release packager copies only the top-level raylib
notice into the archive at `docs/licenses/raylib-LICENSE`; that path exists in a
release archive, not in this source tree, and the packager does not currently
copy every nested vendor notice. Review and include the applicable nested
notices before redistributing a release.

## Vendored raylib

The application builds against vendored raylib 6.0 at `vendor/raylib`; its
upstream source is <https://github.com/raysan5/raylib>. raylib uses the
unmodified zlib/libpng license.

| field | value |
| --- | --- |
| upstream commit | `dbc56a87da87d973a9c5baa4e7438a9d20121d28` |
| upstream Git tree | `2633572876008fd8fb2a45c340b8c6f832f12586` |
| upstream `git archive --format=tar HEAD` SHA-256 | `cfb59d641043b1d129c50073ad1b5355524149305e18c2d404e6d4130ebf2112` |
| license | `vendor/raylib/LICENSE` (zlib/libpng) |

The upstream values above identify the raylib 6.0 release provenance. The
repository tracks raylib as a directory rather than a submodule, so the
checked-in snapshot is identified by its Git subtree object and content hashes:

| field | value |
| --- | --- |
| checked-in `vendor/raylib` subtree | `5de7e7dfa9f72753aad0bd2cc15e0c639333fe83` |
| checked-in subtree tar SHA-256 | `c7de9a1b9cfe4bab5c4a36f67b446ef85e0abf762b517783005e7ae2074d9b66` |
| `vendor/raylib/LICENSE` SHA-256 | `882a5a819cf562aa3583aae3af3f2211dda15c63de9fc8cc4b399a2f9e78d799` |

If the upstream release or checked-in subtree changes, update this page and
`DEPENDENCIES.md`.

```sh
git rev-parse HEAD:vendor/raylib
if command -v sha256sum >/dev/null 2>&1; then
  git archive --format=tar HEAD:vendor/raylib | sha256sum
  sha256sum vendor/raylib/LICENSE
else
  git archive --format=tar HEAD:vendor/raylib | shasum -a 256
  shasum -a 256 vendor/raylib/LICENSE
fi
```

## Toolchain and network boundary

`Dockerfile.toolchain` is based on the immutable image
`ubuntu:24.04@sha256:008173c23f95b170204355c12626cb5a965d779a7e1283b09e9cffbb1bf33ca3`.
It installs Clang, Make, Mesa/X11 development headers, FFmpeg, and Xvfb.
Refreshing it is the only network-dependent step:

```sh
docker buildx build --platform linux/arm64 \
  -f Dockerfile.toolchain -t 3dshit-toolchain:local --load .
docker buildx build --platform linux/arm64 --network=none \
  -t 3dshit-test:local --load .
```

Normal `make` builds and tests use `vendor/raylib`; they do not download raylib
or invoke npm, Cargo, Conan, vcpkg, Homebrew, or `apt`.

## Builds and deterministic packages

On macOS with Apple's Command Line Tools:

```sh
make mac
make package-mac
```

On Linux ARM64 in the application container:

```sh
make linux
make package-linux
```

Direct equivalents are `scripts/package-release.sh mac dist/3dshit-mac.tar.gz`
and `scripts/package-release.sh linux dist/3dshit-linux.tar.gz`.

Packaging sorts members, uses numeric UID/GID zero, normalizes timestamps to
the Unix epoch, writes USTAR, and uses `gzip -n -9`. `TZ=UTC0` is forced while
applying timestamps, so host timezone does not affect the archive. The
manifest and `SHA256SUMS` cover the sorted payload:

```sh
TZ=UTC0   scripts/package-release.sh linux /tmp/3dshit-utc.tar.gz
TZ=UTC+12 scripts/package-release.sh linux /tmp/3dshit-plus12.tar.gz
cmp /tmp/3dshit-utc.tar.gz /tmp/3dshit-plus12.tar.gz
mkdir -p /tmp/3dshit-package-verify
RELEASE_VERIFY_WORKDIR=/tmp/3dshit-package-verify \
  scripts/verify-release-package.sh /tmp/3dshit-utc.tar.gz
```

## Required headless verification

Renderer tests and captures run only in the ARM64 Linux container, under Xvfb:

```sh
mkdir -p test-results && chmod ugo+rwx test-results
docker run --rm --platform linux/arm64 --network=none \
  --cap-drop=ALL --security-opt=no-new-privileges --read-only \
  --tmpfs /tmp:rw,noexec,nosuid,size=256m \
  --mount type=bind,src="$(pwd)/test-results",dst=/workspace/test-results \
  3dshit-test:local sh -lc \
  'xvfb-run -a -s "-screen 0 1440x1000x24" ./scripts/container-test.sh'
```

`development/verification/reproducible-build.3dshit` uses a fixed orthographic camera and
three parts. The container test renders it with this geometry and inspects JSON
for exactly three parts and no diagnostics. Its PNG and inspection output are
captured in `test-results/` and then checked into `development/verification/` with
recorded hashes.

## Source cleanliness and hashes

```sh
git status --short --branch
git diff --check
git ls-files --others --exclude-standard
git diff --stat
```

Investigate every unexpected untracked path. Compare the raylib values above,
package `SHA256SUMS`, and capture hashes with `sha256sum` (or macOS
`shasum -a 256`). A reproducible result requires clean whitespace checks and a
successful package verifier in the pinned, network-disabled container.
