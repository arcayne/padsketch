#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Fails unless every PT_LOAD segment of every .so in an APK is aligned to 16 KB or more.
# Usage: scripts/check-16kb-alignment.sh path/to/app.apk
# Needs unzip and readelf. Set READELF to use another one, such as llvm-readelf.
set -euo pipefail

readonly min_align=0x4000
readelf_bin=${READELF:-readelf}

if [ "$#" -ne 1 ]; then
    echo "usage: $0 path/to/app.apk" >&2
    exit 2
fi
apk=$1
if [ ! -f "$apk" ]; then
    echo "error: no such file: $apk" >&2
    exit 2
fi
for tool in unzip "$readelf_bin"; do
    if ! command -v "$tool" >/dev/null; then
        echo "error: $tool not found" >&2
        exit 2
    fi
done

workdir=$(mktemp -d)
trap 'rm -rf "$workdir"' EXIT

# unzip exits with 11 when nothing matches. An APK without native libraries is a failure
# here: this app always ships one, so its absence means the build is broken.
if ! unzip -q "$apk" '*.so' -d "$workdir"; then
    echo "FAIL: could not extract any .so from $apk" >&2
    exit 1
fi

libraries=0
failures=0
while IFS= read -r -d '' lib; do
    libraries=$((libraries + 1))
    name=${lib#"$workdir"/}
    # In wide output, each LOAD line ends with the segment alignment in hex.
    if ! aligns=$(LC_ALL=C "$readelf_bin" -lW "$lib" | awk '$1 == "LOAD" { print $NF }') ||
        [ -z "$aligns" ]; then
        echo "FAIL  $name: no readable PT_LOAD segments" >&2
        failures=$((failures + 1))
        continue
    fi
    bad=""
    for align in $aligns; do
        if ! [[ $align =~ ^0x[0-9a-fA-F]+$ ]] || ((align < min_align)); then
            bad="$bad $align"
        fi
    done
    if [ -n "$bad" ]; then
        echo "FAIL  $name: PT_LOAD alignment below $min_align:$bad" >&2
        failures=$((failures + 1))
    else
        echo "OK    $name: ${aligns//$'\n'/ }"
    fi
done < <(find "$workdir" -type f -name '*.so' -print0)

if [ "$libraries" -eq 0 ]; then
    echo "FAIL: no .so files in $apk" >&2
    exit 1
fi
if [ "$failures" -gt 0 ]; then
    echo "FAIL: $failures of $libraries libraries are not aligned for 16 KB pages" >&2
    exit 1
fi
echo "OK: $libraries libraries are aligned for 16 KB pages"
