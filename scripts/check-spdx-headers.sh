#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Fails if a tracked source file has no GPL-3.0-or-later SPDX line near the top.
# Usage: scripts/check-spdx-headers.sh
set -euo pipefail

# The header must appear within this many lines.
readonly max_line=5

cd "$(dirname "${BASH_SOURCE[0]}")/.."
git rev-parse --is-inside-work-tree >/dev/null

checked=0
missing=0
while IFS= read -r -d '' file; do
    checked=$((checked + 1))
    if ! head -n "$max_line" -- "$file" |
        grep -E 'SPDX-License-Identifier: GPL-3\.0-or-later([[:space:]]|$)' >/dev/null; then
        echo "missing SPDX header: $file" >&2
        missing=$((missing + 1))
    fi
done < <(git ls-files -z -- \
    '*.c' '*.cc' '*.cpp' '*.cxx' '*.h' '*.hh' '*.hpp' '*.hxx' \
    'CMakeLists.txt' '*/CMakeLists.txt' '*.cmake' \
    '*.kt' '*.kts' \
    '*.sh' \
    '*.yml' '*.yaml')

if [ "$checked" -eq 0 ]; then
    echo "error: no tracked source files found" >&2
    exit 1
fi
if [ "$missing" -gt 0 ]; then
    echo "FAIL: $missing of $checked source files lack the SPDX header" >&2
    exit 1
fi
echo "OK: $checked source files carry the SPDX header"
