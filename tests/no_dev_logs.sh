#!/bin/sh
# Fails while a dev log line is left in drumchop's source or its built file (the release rule: no dev leftovers).
#   tests/no_dev_logs.sh [path/to/drumchop.pack]
set -u
HERE=$(cd "$(dirname "$0")/.." && pwd)
PACK=${1:-$HERE/drumchop.pack}
bad=0
if grep -n -E 'drumchop: dev:|// dev' "$HERE/drumchop/drumchop.cpp"; then echo "FAIL: dev lines in drumchop.cpp"; bad=1; fi
if [ -f "$PACK" ] && LC_ALL=C grep -a -o 'drumchop: dev:[^%]*' "$PACK"; then echo "FAIL: dev log strings in $PACK"; bad=1; fi
[ $bad = 0 ] && echo "no dev logs: ok"
exit $bad
