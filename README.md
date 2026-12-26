# FixSomeBits DriveToolbox

DriveToolbox is a Windows program that shows the condition of all drives in a
computer at a glance: NVMe SSDs, SATA SSDs and hard disks, and USB drives.
It uses `smartctl` from [smartmontools](https://www.smartmontools.org) to read
the data and presents it in a clear, colour-coded interface.

![Main window](docs/screenshots/main_nvme.png)

*Main window with demo data. More pictures: [drive rated "Bad"](docs/screenshots/main_bad.png),
[self-tests](docs/screenshots/selftests.png), [start dialog](docs/screenshots/startup.png).*

## Features

- **Health at a glance**: every drive gets a rating – *Good*, *Caution*, *Bad*
  or *Unknown* – with a coloured badge in the drive list and a large status
  ring showing the remaining life.
- **Plain-language assessment**: the reasons behind the rating, such as
  reallocated or pending sectors, NVMe critical warnings, spare below
  threshold, endurance used up, high temperature, failed self-tests.
- **Names you know**: drives have the number from the Disk Management of
  Windows and their drive letters. The name for `smartctl` is in the details.
- **Key figures**: temperature, power-on hours, power cycles, data written and
  read, remaining life.
- **One table layout for all drives**: ATA attributes and the NVMe health log
  are shown with the same columns (ID, attribute, value, worst, threshold, raw
  value, status). NVMe limits are shown where the specification or the drive
  defines them.
- **Detail tabs**: self-test log, error log, device details (including the
  secure-erase capabilities of NVMe drives) and the full `smartctl -x` output.
- **Self-tests** of ATA and NVMe drives: start a short or extended self-test,
  follow its progress and abort it. Some drives accept the test but do not run
  it, or keep no log of their tests. DriveToolbox tells you so. Some Samsung NVMe
  SSDs, for example, run the next self-test only after a restart of the PC.
- **Save**: HTML report, text (`smartctl -x`), JSON and CSV overview – always
  for all drives.
- **Fast start**: drives are read in parallel; a start dialog shows the
  progress, and the main window opens with all drives already shown.
- **Languages**: German, English, French, Spanish, Italian, Dutch, Polish
  (automatic selection by default).
- **Drive database**: the drive database of smartmontools can be updated with
  one click, see [below](#drive-database).
- Optical drives (CD/DVD/BD) and empty card reader slots are not shown.
- Intel RST/VMD: NVMe drives behind Intel Rapid Storage Technology are
  supported by the bundled smartctl build.

## Requirements

- Windows 10 or 11, 64-bit
- Administrator rights (needed to read the drives)

## Usage

Unpack the ZIP and start `DriveToolbox.exe`. Keep the `smartctl` folder next to
the program.

Command line options:

| Option | Meaning |
|---|---|
| `--export <file>` | Read all drives, save them to `<file>` and exit. The format follows the extension: `.html`, `.txt`, `.json`, `.csv`. Exit code 0 means success. |
| `--update-drivedb` | Update the drive database and exit, without any window. Exit code 0 means that it is up to date now. |
| `--demo <folder>` | Show saved `smartctl -x -j` outputs (`*.json`, optional `*.txt` with the same name) instead of the real drives, e.g. the files in [`demo`](demo). |

## Drive database

`smartctl` has a database that tells what the S.M.A.R.T. values of a drive model
mean and how to talk to USB adapters. The release package contains a current
one. New drives and adapters come out all the time, though, so an update helps
if values of a new drive look strange or a USB drive cannot be read. NVMe
drives connected directly do not need it.

**About > Update drive database…** looks for a newer version in the official
smartmontools repository on GitHub. DriveToolbox

- only goes online after you have confirmed it, and sends no data about your
  drives,
- installs the file only if it has a valid digital signature of the
  smartmontools project. GnuPG is not needed for that,
- never replaces a database by an older one, and asks `smartctl` first whether
  it understands the new one,
- reads all drives again afterwards.

The database is `smartctl\drivedb.h` in the program folder. Its version is shown
in the About window. If you delete the file, `smartctl` uses its built-in
database. Own entries belong in `smartctl\drivedb-add.h`, which is never touched.

## Rating rules

| Rating | Examples |
|---|---|
| Bad | S.M.A.R.T. overall status failed, attribute below threshold now, NVMe critical warning (except temperature), spare below threshold, last self-test failed |
| Caution | reallocated, pending or uncorrectable sectors (SAS: grown defects, uncorrected errors), attribute failed in the past, media errors, endurance ≥ 90 %, temperature at or above the warning limit |
| Unknown | the drive could not be read or does not support S.M.A.R.T. |

Informational notes (CRC errors on the cable, error log entries) are listed but
do not change the rating.

## Building

On Linux with MinGW-w64 (GCC 12 or newer, UCRT), `make` and `zip`:

```sh
./build.sh              # out/x64/DriveToolbox.exe
./smartctl/build.sh     # out/smartctl/smartctl.exe
./package.sh            # out/DriveToolbox-<version>.zip
```

The program is written in C++17 with the Win32 API and GDI+. It uses
[JSON for Modern C++](https://github.com/nlohmann/json) (`src/third_party`).
The icon is generated by `tools/build_ico.py`.

The bundled `smartctl.exe` is a development version of smartmontools with
additions for NVMe drives. Its source code and what is different are in
[`smartctl`](https://github.com/fixsomebits/DriveToolbox/tree/main/smartctl).

## Demo data

The files in [`demo`](demo) are real `smartctl` outputs from test computers
with serial numbers and unique IDs replaced. Two drives are modified on
purpose to show the ratings *Caution* (`05`) and *Bad* (`06`).

## Roadmap

1. Monitoring with notifications
   - 1.1 Windows service that checks the drives at a configurable interval
     (minutes or hours), also without a logged-on user
   - 1.2 Notify only when a rating gets worse or a new finding appears;
     optional reminder while a problem persists
   - 1.3 Notification channels: e-mail (SMTP), ntfy, Telegram, Windows toast
   - 1.4 Tray program without administrator rights: status icon, tooltip,
     menu (open, check now, settings, exit), started at logon
   - 1.5 Settings and credentials stored encrypted in `ProgramData`

## License

GPL-3.0-or-later with an additional attribution term pursuant to section 7(b),
see [`LICENSE`](LICENSE) and [`NOTICE`](NOTICE). The bundled `smartctl` is part
of smartmontools and licensed under GPL-2.0-or-later.

Contact: info@fixsomebits.net
