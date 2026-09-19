#!/bin/sh
set -eu

binary=${1:-./build/linux/3dshit}
fixture=$(mktemp)
output=$(mktemp)
trap 'rm -f "$fixture" "$output"' EXIT HUP INT TERM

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
grep -F '"name":"nested","groupPath":["outer","quoted\"slash\\tab\t"]' "$output" >/dev/null
grep -F '"name":"root","groupPath":[]' "$output" >/dev/null
grep -F '"diagnostics":[]' "$output" >/dev/null

test "$(wc -l <"$output")" -eq 1
echo "inspect JSON contract test passed"
