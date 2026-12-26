#!/bin/sh
set -eu
cd "$(dirname "$0")"
tmpdir="$(mktemp -d)"
trap 'rm -rf "$tmpdir"' EXIT
for name in regression transport extra safety record timing timer; do
  "${CXX:-c++}" -std=c++17 -O2 -Wall -Wextra -Werror -Imocks -I../TEAC6251_v13 "$name.cpp" -o "$tmpdir/$name"
  "$tmpdir/$name"
done
