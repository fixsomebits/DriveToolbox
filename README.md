# FixSomeBits DriveToolbox

DriveToolbox is a Windows program that shows the condition of all drives in a
computer at a glance: NVMe SSDs, SATA SSDs and hard disks, and USB drives.
It uses `smartctl` from [smartmontools](https://www.smartmontools.org) to read
the data and presents it in a clear, colour-coded interface.

![Main window](docs/screenshots/main_nvme.png)

*Main window with demo data. More pictures: [drive rated "Bad"](docs/screenshots/main_bad.png),
[self-tests](docs/screenshots/selftests.png), [dark mode](docs/screenshots/main_dark.png),
[start dialog](docs/screenshots/startup.png).*

## Features

- **Health at a glance**: every drive gets a rating – *Good*, *Caution*, *Bad*
  or *Unknown* – with a coloured badge in the drive list and a large status
  ring showing the remaining life.
- **Plain-language assessment**: the reasons behind the rating, such as
  reallocated or pending sectors, NVMe critical warnings, spare below
  threshold, endurance used up, high temperature, failed self-tests.
- **Counterfeit drives**: NVMe drives that call themselves Samsung but have a
  controller of another manufacturer are pointed out.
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
  for all drives. The window can be saved as a picture (PNG).
- **Automatic refresh** every 1 to 60 minutes while the window is open, with an
  optional sound when a rating gets worse, see [below](#automatic-refresh).
- **Event log**: rating changes can be written to the event log of Windows.
- **Dark mode**: as set in Windows, or always light or dark.
- **Power and noise of hard disks**: shows and changes APM and AAM, see
  [below](#power-and-noise-of-hard-disks).
- **Hide serial numbers** in the window and in everything that is saved, e.g. to
  show the values in a forum.
- **Fast start**: drives are read in parallel; a start dialog shows the
  progress, and the main window opens with all drives already shown.
- **Languages**: German, English, French, Spanish, Italian, Dutch, Polish
  (automatic selection by default).
- **Drive database**: the drive database of smartmontools can be updated with
  one click, see [below](#drive-database).
- Optical drives (CD/DVD/BD) and empty card reader slots are not shown.
- Intel RST/VMD: NVMe drives behind Intel Rapid Storage Technology are
  supported by the bundled smartctl build.
- RAID controllers (**experimental**): the physical drives behind Broadcom/LSI
  MegaRAID, Dell PERC and Intel VROC are shown one by one, see
  [below](#raid-controllers).

## Requirements

- Windows 10 or 11, 64-bit
- Administrator rights (needed to read the drives)

## Usage

Unpack the ZIP and start `DriveToolbox.exe`. Keep the `smartctl` folder next to
the program. DriveToolbox runs with administrator rights, so on a computer with
several users it belongs in a folder that only administrators can change, e.g.
below `C:\Program Files`.

Command line options:

| Option | Meaning |
|---|---|
| `--export <file>` | Read all drives, save them to `<file>` and exit. The format follows the extension: `.html`, `.txt`, `.json`, `.csv`. Exit code 0 means success. |
| `--hide-serials` | With `--export`: hide serial numbers and other unique IDs. |
| `--eventlog` | With `--export`: write rating changes to the event log of Windows. |
| `--update-drivedb` | Update the drive database and exit, without any window. Exit code 0 means that it is up to date now. |
| `--demo <folder>` | Show saved `smartctl -x -j` outputs (`*.json`, optional `*.txt` with the same name) instead of the real drives, e.g. the files in [`demo`](demo). |

With `--export`, only these options count, not the settings of the window, except for
the language. All drives are read, also hard disks in standby.

## Automatic refresh

**Options > Refresh automatically** reads all drives again at the chosen
interval. Hard disks in standby are not woken up, their last values stay and are
marked as older values when you save them. Some USB adapters cannot tell whether a
disk is in standby. Such a disk is read, which can wake it up. The same goes for
SATA disks behind a MegaRAID controller. Some disks also count being read as
activity and then no longer go to standby by themselves; a longer interval helps.

If a rating gets worse or a drive cannot be read any more, the button in the taskbar
flashes, on request with a sound. A drive that is not there any more is not reported.
After a high temperature, a drive counts as good again 4 °C below the limit.

## Event log

**Options > Write rating changes to the Windows event log** writes to the
*Application* log, source `DriveToolbox`, whenever the rating of a drive changes.
A drive that is not rated *Good* when this is switched on is written at once.

| ID | Level | Rating |
|---|---|---|
| 100 | Information | good again |
| 101 | Warning | Caution |
| 102 | Error | Bad |

This works while the window is open, or without it with `--export <file>
--eventlog`, e.g. as a scheduled task. Drives that cannot be read or are
missing are not written.

## Power and noise of hard disks

**Options > Power and noise (APM/AAM)…** is available for ATA/SATA drives that
report one of these features:

- **APM** (Advanced Power Management), 1 to 254: the lower, the more power is
  saved. Up to 127 the drive may go to standby by itself. Very low values park the
  heads often, which adds wear.
- **AAM** (Automatic Acoustic Management), 128 (quiet) to 254 (fast). Mostly older
  hard disks have it.

DriveToolbox reads the value again after each change and tells you if the drive
did not accept it. Many drives forget the setting when they are switched off;
DriveToolbox does not set it again by itself.

## RAID controllers

| Controller | Physical drives | Remarks |
|---|---|---|
| Broadcom/LSI MegaRAID, Dell PERC (`megasas*`, `percsas*` drivers) | SATA, SAS | experimental |
| Intel VROC (`iaVROC`, `iaRNVMe` drivers) | NVMe | experimental |
| Intel RST/VMD | NVMe, SATA | |
| AMD RAID (`rcraid` driver) | SATA | from smartmontools, not tested with DriveToolbox |

*Experimental* means: written according to the known interface of the driver and
tested with a simulated controller only, **not yet with real hardware**. DriveToolbox only
reads these drives: self-tests and APM/AAM are switched off for them, because a controller may
drop a drive from the array if it does not answer in time.

The controllers do not hand over everything. For example, the S.M.A.R.T. overall
status of a SATA drive is derived from its attributes. The RAID volume itself has no
S.M.A.R.T. values and is rated *Unknown*.

If drives are missing, run this command in the program folder. It creates a text file on the
desktop that you can add to an [issue](https://github.com/fixsomebits/DriveToolbox/issues):

```
powershell -ExecutionPolicy Bypass -File tools\raid-info.ps1
```

Look through the file before you publish it: the hex dumps may contain serial numbers.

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
| Caution | reallocated, pending or uncorrectable sectors (SAS: grown defects, uncorrected errors), attribute failed in the past, media errors, possibly counterfeit, endurance ≥ 90 %, temperature at or above the warning limit |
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
additions for NVMe drives and RAID controllers. Its source code and what is different are in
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
