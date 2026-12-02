#!/bin/sh
# Fail when a project C or header file exceeds 1200 lines. cJSON is exempt.
cd "$(dirname "$0")/.." || exit 2
status=0
for f in $(find src include tests -type f \( -name '*.c' -o -name '*.h' \)); do
    n=$(wc -l < "$f")
    if [ "$n" -gt 1200 ]; then
        echo "OVER $n $f"
        status=1
    fi
done
exit "$status"
