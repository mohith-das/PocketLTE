#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-or-later
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
flags="-std=c11 -O2 -Wall -Wextra -Werror -pedantic -Iinclude -I."
cc $flags "$@" logic.c tests/test.c -o "$tmp/test"
"$tmp/test"
mkdir -p "$tmp/driver" "$tmp/freertos"
for header in driver/spi_master.h esp_vfs_fat.h diskio_sdmmc.h freertos/FreeRTOS.h freertos/task.h
do
    : > "$tmp/$header"
done
cc $flags "$@" -I"$tmp" logic.c tests/storage_test.c -o "$tmp/storage"
"$tmp/storage"
c++ -std=c++17 -Wall -Wextra -Werror -pedantic -Iinclude -fsyntax-only tests/smoke/main/smoke.cpp
echo "PASS: C++17 header and smoke consumer syntax"
