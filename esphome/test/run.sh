#!/bin/sh
# Builds and runs the C++ unit tests of the bridge helpers.
set -e
cd "$(dirname "$0")"
out="${TMPDIR:-/tmp}/energy_split_test"
c++ -std=gnu++17 -Wall -Wextra -Werror -o "$out" energy_split_test.cpp
"$out"
