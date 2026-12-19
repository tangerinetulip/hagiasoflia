#!/bin/sh
# Host test of the renderer only (no Zephyr/ZMK). Run from the repo root.
set -eu
cd "$(dirname "$0")/../.."
bin=$(mktemp)
trap 'rm -f "$bin"' EXIT
${CC:-cc} -std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -Iinclude src/astralis_effect.c tests/astralis/test_effect.c -o "$bin"
"$bin"
