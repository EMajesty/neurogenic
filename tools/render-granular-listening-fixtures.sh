#!/usr/bin/env sh
set -eu
if [ "$#" -ne 2 ]; then
    echo "usage: $0 /path/to/neurogenic-scenario-runner OUTPUT_DIRECTORY" >&2
    exit 2
fi
runner=$1
output=$2
mkdir -p "$output"
exec "$runner" --workflow tests/scenarios/listening/granular-listening.json --output "$output"
