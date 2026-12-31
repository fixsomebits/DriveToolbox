#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Builds the bundled smartctl.exe (x64, no DLLs needed) from the sources next to this script.
# Needs make and MinGW-w64 (GCC 12 or newer, UCRT). Output: out/smartctl/smartctl.exe
set -e
cd "$(dirname "$0")/.."
SRC=$(ls smartctl/smartmontools-*.tar.gz)
W=out/smartctl-build
rm -rf "$W"
mkdir -p "$W/src" "$W/obj" out/smartctl
tar -xzf "$SRC" -C "$W/src" --strip-components=1
cd "$W/obj"
../src/configure --host=x86_64-w64-mingw32 "--with-build-info=(DriveToolbox)" "CXXFLAGS=-O1 -Wall -Wextra" > configure.log
make LDFLAGS=-all-static > make.log 2>&1 || { tail -20 make.log; exit 1; }
cd ../../..
x86_64-w64-mingw32-strip -o out/smartctl/smartctl.exe "$W/obj/src/smartctl.exe"
rm -rf "$W"
echo "built: out/smartctl/smartctl.exe"
