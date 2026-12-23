#!/bin/bash
set -eu
cd "$(dirname "$0")"
profile="$PWD/.validation/preview-profile"
mkdir -p "$profile"
exec game/build/native64/pokeemerald-native --data-dir "$profile" "$@"
