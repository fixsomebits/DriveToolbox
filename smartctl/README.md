# The bundled smartctl

`smartctl.exe` in the release package is built from
[smartmontools](https://www.smartmontools.org) (GPL-2.0-or-later). This folder
has everything that belongs to it:

- `smartmontools-8.0-902dcea48b34-raid.tar.gz`: the complete source code. It is the
  development version 8.0 (upstream commit
  [`68d00f0`](https://github.com/smartmontools/smartmontools/commit/68d00f035d8393084bc434f2ef19c072dba7ca0d))
  with these additions, which are being contributed to smartmontools:
  - NVMe drives behind Intel RST/VMD, including self-tests
  - physical drives behind MegaRAID/PERC controllers (`-d megaraid,N`) and Intel
    VROC (`-d vroc,N`) on Windows, experimental
  - NVMe Get Features, large logs in pieces and further logs
  - erase capabilities of NVMe drives (Format NVM, Sanitize)
- `build.sh`: builds `out/smartctl/smartctl.exe` with MinGW-w64
- `drivedb.h`: the drive database for this version, signed by the smartmontools
  project and unchanged. DriveToolbox can replace it by a newer one.
