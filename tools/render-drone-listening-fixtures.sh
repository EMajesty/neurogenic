#!/usr/bin/env sh
set -eu
if [ "$#" -ne 2 ]; then
    echo "usage: $0 /path/to/neurogenic-scenario-runner OUTPUT_DIRECTORY" >&2
    exit 2
fi
mkdir -p "$2"
exec "$1" --workflow tests/scenarios/listening/drone-listening.json --output "$2"
