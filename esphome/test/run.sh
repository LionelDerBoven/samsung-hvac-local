#!/bin/sh
# Builds and runs the C++ unit tests of the bridge helpers.
set -e
cd "$(dirname "$0")"
for test in energy_split_test energy_counter_test non_nasa_test; do
  out="${TMPDIR:-/tmp}/$test"
  c++ -std=gnu++17 -Wall -Wextra -Werror -o "$out" "$test.cpp"
  "$out"
done
