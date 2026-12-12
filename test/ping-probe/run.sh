#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
build=$(mktemp -d)
trap 'rm -rf -- "$build"' EXIT
objects=()
for source in src/lwmqtt/*.c; do
  object="$build/$(basename "${source%.c}").o"
  "${CC:-cc}" -std=c99 -Wall -Wextra -c "$source" -o "$object"
  objects+=("$object")
done
"${CXX:-c++}" -std=c++11 -Wall -Wextra -Itest/ping-probe/fakes -Isrc src/MQTTClient.cpp test/ping-probe/main.cpp "${objects[@]}" -o "$build/test"
"$build/test"
printf '%s\n' 'MQTT PINGRESP probe cases passed'
