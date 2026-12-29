#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Cross build of DriveToolbox.exe (x64) with MinGW-w64 (GCC 12 or newer).
# Output: out/x64/DriveToolbox.exe
set -e
cd "$(dirname "$0")"
CXX=${CXX:-x86_64-w64-mingw32-g++}
WINDRES=${WINDRES:-x86_64-w64-mingw32-windres}
OUT=out/x64
mkdir -p "$OUT"
$WINDRES -O coff -Isrc src/DriveToolbox.rc -o "$OUT/res.o"
$CXX -std=c++17 -O2 -Wall -Wextra -Wno-missing-field-initializers -municode -mwindows \
  -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00 -Isrc/third_party \
  src/main.cpp src/drive.cpp src/lang.cpp src/util.cpp src/export.cpp src/drivedb.cpp src/shell.cpp src/selftest.cpp "$OUT/res.o" \
  -o "$OUT/DriveToolbox.exe" -static -s \
  -lwinhttp -ldwmapi -lbcrypt -lcomctl32 -lgdiplus -lcomdlg32 -lshlwapi -lole32 -loleaut32 -luuid -luxtheme -lshell32 -ladvapi32 -lgdi32 -luser32
rm -f "$OUT/res.o"
echo "built: $OUT/DriveToolbox.exe"
