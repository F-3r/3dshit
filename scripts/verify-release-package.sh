#!/bin/sh
set -eu

usage() {
    echo "usage: $0 PACKAGE.tar.gz" >&2
    exit 2
}

[ "$#" -eq 1 ] || usage
archive=$1
[ -f "$archive" ] || {
    echo "error: package does not exist: $archive" >&2
    exit 1
}
[ "$(uname -s)" = Linux ] || {
    echo "error: release package verification must run on Linux ARM64" >&2
    exit 1
}
case "$(uname -m)" in
    aarch64|arm64) ;;
    *)
        echo "error: release package verification requires ARM64, got $(uname -m)" >&2
        exit 1
        ;;
esac
command -v xvfb-run >/dev/null 2>&1 || {
    echo "error: xvfb-run is required for release package verification" >&2
    exit 1
}

work_parent=${RELEASE_VERIFY_WORKDIR:-.}
[ -d "$work_parent" ] && [ -w "$work_parent" ] || {
    echo "error: verification work directory is not writable: $work_parent" >&2
    exit 1
}
work=$(mktemp -d "$work_parent/.3dshit-package-verify.XXXXXX")
trap 'rm -rf "$work"' EXIT HUP INT TERM

# Validate the complete archive member set before extraction.  In particular,
# do not rely on tar's path handling to contain traversal, links, or special
# files: only the known regular files from one exact package root are allowed.
members=$work/members
listing=$work/listing
tar -tzf "$archive" > "$members"
tar -tvzf "$archive" > "$listing"
[ -s "$members" ] || {
    echo "error: package archive is empty" >&2
    exit 1
}

if ! awk 'substr($0, 1, 1) != "-" { bad = 1 }
    END { exit bad }' "$listing"; then
    echo "error: package contains a non-regular tar member" >&2
    exit 1
fi

duplicate=$(LC_ALL=C sort "$members" | uniq -d)
[ -z "$duplicate" ] || {
    echo "error: package contains duplicate tar members" >&2
    exit 1
}

expected=$work/expected
while IFS= read -r member; do
    case "$member" in
        ''|/*|*/../*|../*|*/..|..|*/./*|./*)
            echo "error: unsafe tar member path: $member" >&2
            exit 1
            ;;
        3dshit-linux/*) relative=${member#3dshit-linux/} ;;
        *)
            echo "error: unexpected tar root or member: $member" >&2
            exit 1
            ;;
    esac

    case "$relative" in
        bin/3dshit|README.md|DEPENDENCIES.md|MANIFEST.txt|SHA256SUMS|\
        docs/language-reference.md|docs/licenses/raylib-LICENSE) ;;
        examples/*.3dshit)
            case "$relative" in
                examples/*/*)
                    echo "error: nested example path is not allowed: $member" >&2
                    exit 1
                    ;;
                esac
            ;;
        *)
            echo "error: unexpected package member: $member" >&2
            exit 1
            ;;
    esac
    printf '%s\n' "$relative"
done < "$members" | LC_ALL=C sort > "$expected"

package_root=3dshit-linux
tar -xzf "$archive" -C "$work"
root=$work/$package_root

unexpected=$(find "$root" -mindepth 1 ! -type f ! -type d -print)
[ -z "$unexpected" ] || {
    echo "error: extracted package contains a non-file/non-directory" >&2
    exit 1
}
actual=$work/actual
find "$root" -type f -print | sed "s#^$root/##" | LC_ALL=C sort > "$actual"
if ! cmp -s "$expected" "$actual"; then
    echo "error: extracted package contents differ from validated archive members" >&2
    exit 1
fi

for required in \
    "$root/bin/3dshit" \
    "$root/examples/package-smoke.3dshit" \
    "$root/README.md" \
    "$root/DEPENDENCIES.md" \
    "$root/docs/language-reference.md" \
    "$root/docs/licenses/raylib-LICENSE" \
    "$root/MANIFEST.txt" \
    "$root/SHA256SUMS"; do
    [ -f "$required" ] || {
        echo "error: package is missing $required" >&2
        exit 1
    }
done
[ -x "$root/bin/3dshit" ] || {
    echo "error: packaged binary is not executable" >&2
    exit 1
}

payload=$work/payload
checksum_paths=$work/checksum-paths
checksum_paths_raw=$work/checksum-paths.raw
sed '/^SHA256SUMS$/d' "$expected" > "$payload"
if ! awk '
    {
        if (NF != 2 || length($1) != 64 || $1 !~ /^[[:xdigit:]]+$/ || $2 == "SHA256SUMS") {
            bad = 1
        } else {
            print $2
        }
    }
    END { exit bad }
' "$root/SHA256SUMS" > "$checksum_paths_raw"; then
    echo "error: malformed or circular SHA256SUMS manifest" >&2
    exit 1
fi
LC_ALL=C sort "$checksum_paths_raw" > "$checksum_paths"
if ! cmp -s "$payload" "$checksum_paths"; then
    echo "error: SHA256SUMS does not cover exactly every payload file" >&2
    exit 1
fi
if command -v sha256sum >/dev/null 2>&1; then
    (CDPATH= cd -- "$root" && sha256sum -c SHA256SUMS)
else
    (CDPATH= cd -- "$root" && shasum -a 256 -c SHA256SUMS)
fi

(CDPATH= cd -- "$root" && \
    LIBGL_ALWAYS_SOFTWARE=1 xvfb-run -a -s "-screen 0 1440x1000x24" \
        ./bin/3dshit render examples/package-smoke.3dshit \
        --output package-smoke.png && \
    ./bin/3dshit inspect examples/package-smoke.3dshit --json \
        > package-smoke.inspect.json)

if [ -n "${RELEASE_VERIFY_WORKDIR:-}" ]; then
    cp -p "$root/package-smoke.png" "$RELEASE_VERIFY_WORKDIR/package-smoke.png"
    cp -p "$root/package-smoke.inspect.json" \
        "$RELEASE_VERIFY_WORKDIR/package-smoke.inspect.json"
fi

[ -s "$root/package-smoke.png" ] || {
    echo "error: packaged render did not create a non-empty PNG" >&2
    exit 1
}
[ -s "$root/package-smoke.inspect.json" ] || {
    echo "error: packaged inspect did not create non-empty JSON" >&2
    exit 1
}
grep -F '"ok":true' "$root/package-smoke.inspect.json" >/dev/null || {
    echo "error: packaged inspect did not report success" >&2
    exit 1
}
grep -F '"partCount":3' "$root/package-smoke.inspect.json" >/dev/null || {
    echo "error: packaged inspect reported an unexpected part count" >&2
    exit 1
}
grep -F '"diagnostics":[]' "$root/package-smoke.inspect.json" >/dev/null || {
    echo "error: packaged inspect reported diagnostics" >&2
    exit 1
}
echo "verified $archive (PNG and inspect JSON are non-empty)"
