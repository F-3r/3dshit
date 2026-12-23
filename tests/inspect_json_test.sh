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
"#80c0ff" sky-color
"#402010" ground-color
0.35 fill-intensity
"#ffc080" rim-color
0.4 rim-intensity
5 rim-power
"#102030" outline-color
0.08 outline-width
"#40302080" shadow-color
0.65 shadow-opacity
0.75 shadow-softness
point-light 1 2 3 position 1 0 0 color 2 intensity 0.5 range add
beveled-cylinder add
EOF
"$binary" inspect "$explicit_fixture" --json >"$output"
grep -F '"ok":true' "$output" >/dev/null
grep -F '"lighting":{"direction":[' "$output" >/dev/null
grep -F '"intensity":0.5' "$output" >/dev/null
grep -F '"skyColor":[0.501960814,0.752941191,1,1]' "$output" >/dev/null
grep -F '"groundColor":[0.250980407,0.125490203,0.0627451017,1]' "$output" >/dev/null
grep -F '"fillIntensity":0.349999994' "$output" >/dev/null
grep -F '"rimColor":[1,0.752941191,0.501960814,1]' "$output" >/dev/null
grep -F '"rimIntensity":0.400000006' "$output" >/dev/null
grep -F '"pointLights":[{"position":[1,2,3],"color":[1,0,0,1],"intensity":2,"range":0.5}]' "$output" >/dev/null
grep -F '"primitive":"beveled-cylinder"' "$output" >/dev/null
grep -F '"rimPower":5' "$output" >/dev/null
grep -F '"effects":{"outlineColor":[0.0627451017,0.125490203,0.188235298,1]' "$output" >/dev/null
grep -F '"outlineWidth":0.0799999982' "$output" >/dev/null
grep -F '"shadowColor":[0.250980407,0.188235298,0.125490203,0.501960814]' "$output" >/dev/null
grep -F '"shadowOpacity":0.649999976' "$output" >/dev/null
grep -F '"shadowSoftness":0.75' "$output" >/dev/null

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
grep -F '"effects":null' "$output" >/dev/null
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
