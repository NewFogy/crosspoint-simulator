#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
build_dir=$(mktemp -d "${TMPDIR:-/tmp}/sim-random.XXXXXX")
trap 'rm -rf "$build_dir"' EXIT
c++ -std=c++20 -Wall -Wextra -Isrc tests/random-seed.cpp -o "$build_dir/random"
a=$(CROSSPOINT_SIM_RANDOM_SEED=42 "$build_dir/random")
b=$(CROSSPOINT_SIM_RANDOM_SEED=42 "$build_dir/random")
c=$(CROSSPOINT_SIM_RANDOM_SEED=43 "$build_dir/random")
u1=$("$build_dir/random")
u2=$("$build_dir/random")
[ "$a" = "$b" ] || { echo "the same seed must repeat the numbers" >&2; exit 1; }
[ "$a" != "$c" ] || { echo "a different seed must change the numbers" >&2; exit 1; }
[ "$u1" != "$u2" ] || { echo "with no seed the numbers must differ between runs" >&2; exit 1; }
echo "simulator random seed: ok"
