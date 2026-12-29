#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Release package out/DriveToolbox-<version>.zip. Run build.sh and smartctl/build.sh before.
set -e
cd "$(dirname "$0")"
V=$(sed -n 's/^#define APP_VERSION  *"\(.*\)"/\1/p' src/version.h)
N=DriveToolbox-$V
rm -rf out/pkg "out/$N.zip"
mkdir -p "out/pkg/$N/smartctl"
cp out/x64/DriveToolbox.exe LICENSE NOTICE README.md "out/pkg/$N/"
mkdir -p "out/pkg/$N/tools" "out/pkg/$N/licenses"
cp licenses/*.txt "out/pkg/$N/licenses/"
cp tools/raid-info.ps1 "out/pkg/$N/tools/"
cp out/smartctl/smartctl.exe smartctl/drivedb.h "out/pkg/$N/smartctl/"
tar -xzOf smartctl/smartmontools-*.tar.gz --wildcards 'smartmontools-*/COPYING' > "out/pkg/$N/smartctl/COPYING"
(cd out/pkg && zip -qr "../$N.zip" "$N")
rm -rf out/pkg
(cd out && sha256sum "$N.zip")
