# Vendored dependencies

3dshit does not download dependencies during normal builds.

For the complete license status, provenance audit, offline build boundary,
deterministic packaging rules, and verification commands, see
[`development/reproducible-build.md`](development/reproducible-build.md).

## raylib

- Upstream: `https://github.com/raysan5/raylib`
- Release: `6.0`
- Commit: `dbc56a87da87d973a9c5baa4e7438a9d20121d28`
- Git tree: `2633572876008fd8fb2a45c340b8c6f832f12586`
- SHA-256 of `git archive --format=tar HEAD`: `cfb59d641043b1d129c50073ad1b5355524149305e18c2d404e6d4130ebf2112`
- Local path: `vendor/raylib`
- License: zlib/libpng (`vendor/raylib/LICENSE`)

The commit and tree shown above are the upstream `6.0` release provenance.
This repository tracks that source as a directory rather than a submodule. The
checked-in subtree currently has object ID
`5de7e7dfa9f72753aad0bd2cc15e0c639333fe83`, a tar SHA-256 of
`c7de9a1b9cfe4bab5c4a36f67b446ef85e0abf762b517783005e7ae2074d9b66`, and a
top-level license SHA-256 of
`882a5a819cf562aa3583aae3af3f2211dda15c63de9fc8cc4b399a2f9e78d799`.
To verify the checked-in source:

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
