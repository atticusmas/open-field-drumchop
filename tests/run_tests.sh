#!/bin/sh
# drumchop's checks on a computer, under the address and undefined-behaviour sanitizers:
#   host_test  the plain code (drumchop/dc_core.h)
#   page_test  drumchop/drumchop.cpp itself, the base's helpers and the unit's words stood in for
#   OPEN_FIELD=<a checkout of open-field> sh tests/run_tests.sh
# It reads open-field's module/build_r6e_card.h (base 43 or later). A C++17 compiler (c++) is all it needs.
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
[ -n "${OPEN_FIELD:-}" ] && [ -f "$OPEN_FIELD/module/build_r6e_card.h" ] || { echo "name a checkout of open-field in OPEN_FIELD"; exit 2; }
OUT=$(mktemp -d "${TMPDIR:-/tmp}/drumchop-checks.XXXXXX")
c++ -std=c++17 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -o "$OUT/host_test" "$HERE/host_test.cpp"
"$OUT/host_test"
c++ -std=c++17 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -Wall \
    -Wno-unused-function -Wno-unused-variable -DOP1F_HOST '-Dstatic_assert(...)=' -I"$OPEN_FIELD/module" -o "$OUT/page_test" "$HERE/page_test.cpp"
"$OUT/page_test"
rm -rf "$OUT"
