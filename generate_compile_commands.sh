#!/usr/bin/env bash
#
# generate_compile_commands.sh
#
# Compiles both tx/ and rx/ sketches with arduino-cli, then merges their
# compile_commands.json files into a single root compile_commands.json.
# Additionally injects synthetic entries for shared library files in lib/
# so that clangd can resolve their includes properly.
#
# Usage: ./generate_compile_commands.sh
# Run from the project root directory.

set -euo pipefail

PROJECT_ROOT="$(cd "$(dirname "$0")" && pwd)"
cd "$PROJECT_ROOT"

# ── Configuration ────────────────────────────────────────────────────
SKETCHES=(tx rx)
# this fqbn should live in the sketch.yaml file of each directory
# FQBN="esp32:esp32:sparkfun_pro_micro_esp32c3"

# Additional include paths needed by lib/ files (Wire, MFRC522v2, etc.)
# Adjust these if you install libraries elsewhere.
EXTRA_INCLUDES=(
  "-I/Users/isaisanchez/Library/Arduino15/packages/esp32/hardware/esp32/3.3.7/libraries/Wire/src"
  "-I/Users/isaisanchez/Documents/Arduino/libraries/RFID_MFRC522v2/src"
)

# ── Step 1: Compile each sketch ─────────────────────────────────────
# this'll write compile_commands.json files to each sketch's build/ directory
for sketch in "${SKETCHES[@]}"; do
  echo "▸ Compiling ${sketch}/ ..."
  arduino-cli compile \
    --build-path "./${sketch}/build" \
    --libraries ./lib/ \
    "./${sketch}"
  echo "  ✓ ${sketch} compiled"
done

# ── Step 2: Merge compile_commands.json from both sketches ───────────
echo "▸ Merging compile_commands.json ..."
jq -s 'add | unique_by(.file)' \
  tx/build/compile_commands.json \
  rx/build/compile_commands.json \
  > compile_commands.json.tmp

# ── Step 3: Extract a reference C++ compile command (from tx sketch) ─
# We'll use this as a template for synthetic lib/ entries.
REF_ARGS=$(jq '.[0].arguments' tx/build/compile_commands.json)
REF_DIR=$(jq -r '.[0].directory' tx/build/compile_commands.json)

# ── Step 4: Generate synthetic entries for lib/**/*.cpp and lib/**/*.h
# This tells clangd how to parse shared library files.
echo "▸ Generating entries for lib/ files ..."
LIB_ENTRIES="[]"

for src in $(find lib -name '*.cpp' -o -name '*.h' 2>/dev/null); do
  ABS_PATH="$(cd "$PROJECT_ROOT" && pwd)/${src}"

  # Build args: take reference args, replace the source file and output,
  # add extra include paths for libraries the lib/ code depends on.
  ENTRY_ARGS=$(echo "$REF_ARGS" | jq --arg file "$ABS_PATH" --argjson extras "$(printf '%s\n' "${EXTRA_INCLUDES[@]}" | jq -R . | jq -s .)" '
    # Remove the last 3 elements (source file, -o, output file)
    .[:-3]
    # Add extra include paths
    + $extras
    # Add the lib directory itself as an include path
    + ["-I'"$PROJECT_ROOT"'/lib"]
    # Add this source file, -o, /dev/null
    + [$file, "-o", "/dev/null"]
  ')

  ENTRY=$(jq -n --arg dir "$REF_DIR" --argjson args "$ENTRY_ARGS" --arg file "$ABS_PATH" '{
    directory: $dir,
    arguments: $args,
    file: $file
  }')

  LIB_ENTRIES=$(echo "$LIB_ENTRIES" | jq --argjson entry "$ENTRY" '. + [$entry]')
done

# ── Step 5: Merge lib entries into final compile_commands.json ───────
jq -s '.[0] + .[1]' compile_commands.json.tmp <(echo "$LIB_ENTRIES") > compile_commands.json
rm -f compile_commands.json.tmp

NUM_ENTRIES=$(jq 'length' compile_commands.json)
echo "✓ compile_commands.json generated with $NUM_ENTRIES entries"
echo "  Restart clangd in neovim (:LspRestart) to pick up changes."
