#!/bin/sh
set -eu

binary=${1:-./build/linux/3dshit}
fixture=$(mktemp)
explicit_fixture=$(mktemp)
failure_fixture=$(mktemp)
output=$(mktemp)
trap 'rm -f "$fixture" "$explicit_fixture" "$failure_fixture" "$output"' EXIT HUP INT TERM

cat >"$fixture" <<'EOF'
"outer" group
  "quoted\"slash\\tab\t" group
    cube "nested" name add
  end-group
end-group
sphere "root" name add
EOF

"$binary" inspect "$fixture" --json >"$output"

# Exercise the executable's complete file -> interpreter -> JSON path. These
# fixed-string assertions cover nested paths, an ungrouped part's empty path,
# and escaping of quotes, backslashes, and a tab in a group name.
grep -F '"ok":true' "$output" >/dev/null
grep -F '"schemaVersion":1' "$output" >/dev/null
grep -F '"languageVersion":1' "$output" >/dev/null
grep -F '"cameraMode":"orbit-perspective"' "$output" >/dev/null
grep -F '"material":{"default":{"metallic":0,"roughness":0.5,"specular":0.25,"opacity":1},"perPartOverrides":[]}' "$output" >/dev/null
grep -F '"name":"nested"' "$output" >/dev/null
grep -F '"groupPath":["outer","quoted\"slash\\tab\t"]' "$output" >/dev/null
grep -F '"name":"root"' "$output" >/dev/null
grep -F '"diagnostics":[]' "$output" >/dev/null

test "$(wc -l <"$output")" -eq 1

cat >"$explicit_fixture" <<'EOF'
3dshit 1
cube add
EOF
"$binary" inspect "$explicit_fixture" --json >"$output"
grep -F '"schemaVersion":1' "$output" >/dev/null
grep -F '"languageVersion":1' "$output" >/dev/null
grep -F '"ok":true' "$output" >/dev/null
grep -F '"partCount":1' "$output" >/dev/null

cat >"$explicit_fixture" <<'EOF'
3dshit 1
camera-fixed-orthographic
cube add
EOF
"$binary" inspect "$explicit_fixture" --json >"$output"
grep -F '"cameraMode":"fixed-orthographic"' "$output" >/dev/null

cat >"$explicit_fixture" <<'EOF'
3dshit 1
0.5 1 0.375 light-direction
0.5 light-intensity
cube add
EOF
"$binary" inspect "$explicit_fixture" --json >"$output"
grep -F '"ok":true' "$output" >/dev/null
grep -F '"lighting":{"direction":[' "$output" >/dev/null
grep -F '"intensity":0.5' "$output" >/dev/null

cat >"$failure_fixture" <<'EOF'
3dshit 1
unknown
EOF
if "$binary" inspect "$failure_fixture" --json >"$output"; then
    echo "error: invalid versioned source unexpectedly succeeded" >&2
    exit 1
fi
grep -F '"schemaVersion":1' "$output" >/dev/null
grep -F '"languageVersion":1' "$output" >/dev/null
grep -F '"ok":false' "$output" >/dev/null
grep -F '"model":null' "$output" >/dev/null
grep -F '"cameraMode":null' "$output" >/dev/null
grep -F '"lighting":null' "$output" >/dev/null
grep -F '"material":null' "$output" >/dev/null
grep -F '"diagnostics":[{"line":2,"column":1,"message":"unknown word '\''unknown'\''"}]' "$output" >/dev/null

printf '3dshit latest\n' >"$failure_fixture"
if "$binary" inspect "$failure_fixture" --json >"$output"; then
    echo "error: malformed version unexpectedly succeeded" >&2
    exit 1
fi
grep -F '"languageVersion":null' "$output" >/dev/null
grep -F '"model":null' "$output" >/dev/null
grep -F '"diagnostics":[' "$output" >/dev/null

echo "inspect JSON contract test passed"
