#!/usr/bin/env sh
set -eu

if [ "$#" -ne 1 ]; then
  echo "usage: $0 OUTPUT_DIRECTORY" >&2
  exit 2
fi

runner=${NEUROGENIC_SCENARIO_RUNNER:-./build/dev/neurogenic-scenario-runner}
exec "$runner" --workflow tests/scenarios/listening/granular-effect-listening.json --output "$1"
