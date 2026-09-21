#!/bin/sh
set -eu

usage() {
    echo "usage: $0 mac|linux OUTPUT.tar.gz" >&2
    exit 2
}

[ "$#" -eq 2 ] || usage
platform=$1
output=$2
case "$platform" in
    mac|linux) ;;
    *) echo "error: unsupported release platform: $platform" >&2; exit 2 ;;
esac

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
repo_dir=$(CDPATH= cd -- "$script_dir/.." && pwd)
binary=$repo_dir/build/$platform/3dshit
[ -f "$binary" ] || { echo "error: release binary does not exist: $binary" >&2; exit 1; }
[ -x "$binary" ] || { echo "error: release binary is not executable: $binary" >&2; exit 1; }

for required in README.md DEPENDENCIES.md docs/reference/language.md \
    docs/examples development/verification/package-smoke.3dshit \
    vendor/raylib/LICENSE; do
    [ -e "$repo_dir/$required" ] || {
        echo "error: required release path is missing: $repo_dir/$required" >&2
        exit 1
    }
done

case "$output" in
    /*) output_abs=$output ;;
    *) output_abs=$PWD/$output ;;
esac
package_name=3dshit-$platform
stage=$(mktemp -d "${TMPDIR:-/tmp}/3dshit-package.XXXXXX")
trap 'rm -rf "$stage"' EXIT HUP INT TERM
root=$stage/$package_name
mkdir -p "$root/bin" "$root/examples" "$root/docs/licenses"
cp -p "$binary" "$root/bin/3dshit"
cp -p "$repo_dir/README.md" "$repo_dir/DEPENDENCIES.md" "$root/"
cp -p "$repo_dir/docs/reference/language.md" "$root/docs/"
cp -p "$repo_dir/vendor/raylib/LICENSE" "$root/docs/licenses/raylib-LICENSE"

find "$repo_dir/docs/examples" -type f -name '*.3dshit' -print |
    LC_ALL=C sort |
    while IFS= read -r example; do
        relative=${example#"$repo_dir/docs/examples/"}
        mkdir -p "$root/examples/$(dirname -- "$relative")"
        cp -p "$example" "$root/examples/$relative"
    done
cp -p "$repo_dir/development/verification/package-smoke.3dshit" \
    "$root/examples/package-smoke.3dshit"

cat > "$root/MANIFEST.txt" <<EOF
3dshit release package
format-version: 1
platform: $platform
executable: bin/3dshit

Files are listed in SHA256SUMS with deterministic, normalized archive metadata.
SHA256SUMS covers every regular package file except itself; the verifier checks
that exact coverage and then validates all listed hashes to avoid a circular
self-hash.
EOF

hash_file() {
    if command -v sha256sum >/dev/null 2>&1; then
        sha256sum "$1" | awk '{print $1}'
    else
        shasum -a 256 "$1" | awk '{print $1}'
    fi
}

(
    CDPATH= cd -- "$root"
    find . -type f ! -name SHA256SUMS -print | sed 's#^./##' | LC_ALL=C sort |
        while IFS= read -r file; do
            printf '%s  %s\n' "$(hash_file "$file")" "$file"
        done
) > "$root/SHA256SUMS"

# Normalize timestamps, ownership, and ordering so repeated packaging of the
# same inputs produces the same gzip stream.  touch -t interprets its argument
# in the local timezone on both GNU and BSD systems, so force UTC explicitly.
TZ=UTC0 find "$root" -exec touch -t 197001010000 {} +
file_list=$stage/file-list
(CDPATH= cd -- "$stage" && find "$package_name" -type f -print | LC_ALL=C sort) > "$file_list"
mkdir -p "$(dirname -- "$output_abs")"
archive=$stage/archive.tar
if tar --version 2>/dev/null | grep -q 'GNU tar'; then
    tar --format=ustar --sort=name --mtime='1970-01-01 00:00:00Z' \
        --owner=0 --group=0 --numeric-owner -cf "$archive" -C "$stage" -T "$file_list"
else
    tar --format=ustar --uid 0 --gid 0 --uname '' --gname '' --numeric-owner \
        --no-fflags --no-xattrs --no-acls -cf "$archive" -C "$stage" -T "$file_list"
fi
gzip -n -9 "$archive"
mv "$archive.gz" "$output_abs"
echo "created $output_abs"
