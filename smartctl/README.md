# The bundled smartctl

`smartctl.exe` in the release package is built from
[smartmontools](https://www.smartmontools.org) (GPL-2.0-or-later). This folder
has everything that belongs to it:

- `smartmontools-8.0-modified.tar.gz`: the complete source code. It is the release
  [smartmontools 8.0](https://github.com/smartmontools/smartmontools/releases/tag/v8.0)
  of 2026-12-31 with these additions, which are being contributed to smartmontools
  (see also `doc/CHANGELOG.md` in the archive):
  - NVMe drives behind Intel RST/VMD, including self-tests
  - physical drives behind MegaRAID/PERC controllers (`-d megaraid,N`) and Intel
    VROC (`-d vroc,N`) on Windows, experimental
  - NVMe Get Features, large logs also from drivers that cannot read them in pieces, further logs
  - erase capabilities of NVMe drives (Format NVM, Sanitize)
- `build.sh`: builds `out/smartctl/smartctl.exe` with MinGW-w64
- `drivedb.h`: the drive database for this version, signed by the smartmontools
  project and unchanged. DriveToolbox can replace it by a newer one.
