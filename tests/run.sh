#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
: "${CJSON_DIR:=firmware/managed_components/espressif__cjson/cJSON}"
test -f "$CJSON_DIR/cJSON.c"
binary="$(mktemp -t a2ui-tests)"
trap 'rm -f "$binary"' EXIT
cc -std=c99 -Wall -Wextra -Werror -I"$CJSON_DIR" -Ifirmware/main \
    firmware/main/surface.c "$CJSON_DIR/cJSON.c" tests/test_surface.c -lm -o "$binary"
"$binary"
python3 -m unittest discover -s tests -p 'test_*.py'
