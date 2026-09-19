# Vendored dependencies

3dshit does not download dependencies during normal builds.

## raylib

- Upstream: `https://github.com/raysan5/raylib`
- Release: `6.0`
- Commit: `dbc56a87da87d973a9c5baa4e7438a9d20121d28`
- Git tree: `2633572876008fd8fb2a45c340b8c6f832f12586`
- SHA-256 of `git archive --format=tar HEAD`: `cfb59d641043b1d129c50073ad1b5355524149305e18c2d404e6d4130ebf2112`
- Local path: `vendor/raylib`
- License: zlib/libpng (`vendor/raylib/LICENSE`)

The commit shown above is the commit referenced by the upstream `6.0` release. To verify the checked-out source:

```sh
git -C vendor/raylib rev-parse HEAD
git -C vendor/raylib archive --format=tar HEAD | shasum -a 256
```
