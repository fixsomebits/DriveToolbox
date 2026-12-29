// SPDX-License-Identifier: GPL-3.0-or-later
// DriveToolbox - drive information and S.M.A.R.T. status
// Copyright (c) 2026 Markus Debus
//
// Data model: one Drive per device reported by smartctl, health evaluation.

#pragma once

#include <string>
#include <vector>
#include <cstdint>
#include "third_party/json.hpp"
#include "selftest.h"

using json = nlohmann::json;

enum class Health { Unknown = -1, Good = 0, Caution = 1, Bad = 2 };

// One finding of the health evaluation (text already localized)
struct Finding {
  Health level;          // Good = informational only
  std::wstring text;
};

struct Drive {
  // From --scan-open
  std::string dev_name;     // e.g. /dev/sda
  std::string dev_type;     // e.g. ata, nvme, sat, sntjmicron
  std::string protocol;     // ATA, NVMe, SCSI
  std::string id;           // identifies the drive as long as the program runs: drives behind a RAID controller share dev_name

  // smartctl output
  json        j;            // smartctl -x -j
  std::string text;         // smartctl -x
  int         exit_status = 0;
  bool        read_ok = false;

  // Extracted values (-1 / empty if unknown)
  std::wstring model, serial, firmware, interface_str, family;
  uint64_t capacity_bytes = 0;
  int      temperature = -1, temp_warn = -1, temp_crit = -1;
  int64_t  power_on_hours = -1, power_cycles = -1;
  int64_t  bytes_written = -1, bytes_read = -1; // approx., from host_writes/host_reads
  int      endurance_used = -1;                 // percent
  int      spare = -1, spare_threshold = -1;    // percent
  int      rotation_rate = -1;                  // 0 = SSD
  bool     is_usb = false;
  int      bus = -1;                            // STORAGE_BUS_TYPE reported by Windows, -1 = unknown
  int      disk_no = -1;                        // number in the Disk Management of Windows, -1 = unknown
  std::wstring letters;                         // drive letters, e.g. "C:, D:"
  bool     asleep = false;                      // in standby: not read again, these are older values
  bool     no_medium = false;                   // empty card reader slot
  bool     selftest_supported = false;
  bool     selftest_no_log = false;   // ATA: tests are said to be supported, but there is no log of them
  int      selftest_short_min = -1, selftest_long_min = -1;

  Health   health = Health::Unknown;
  std::vector<Finding> findings;
  bool     only_hot = false;            // the temperature is the only reason for "Caution"
  Health   rating = Health::Unknown;    // health without going back and forth at the temperature limit, for alarm and event log

  SelfTestState selftest;

  // Helpers
  bool is_nvme() const { return protocol == "NVMe"; }
  bool behind_raid() const { return !raid_name().empty(); }
  std::wstring raid_name() const;       // "MegaRAID 1:8" (SCSI port:number of the drive), empty if not behind a RAID controller
  bool is_ata()  const { return protocol == "ATA"; }
  std::wstring name() const;            // "Disk 0", or the name used by smartctl if Windows does not know it
  std::wstring name_letters() const;    // "Disk 0 (C:, D:)"
  std::wstring smartctl_name() const;   // "/dev/sda  (-d ata)"
  std::wstring type_label() const;      // e.g. "NVMe", "SATA SSD", "USB (NVMe)"
};

// Fill extracted values from d.j and evaluate health
void analyze_drive(Drive & d);

// Life left in percent (100 - endurance used), -1 if unknown
int life_left(const Drive & d);
bool is_optical_drive(const Drive & d); // CD/DVD/BD drives are not shown

// One row of the S.M.A.R.T. table. ATA attributes and the NVMe health log
// use the same columns; columns that NVMe does not have stay "–".
struct AttrRow {
  std::wstring id, name, value, worst, thresh, raw, status;
  Health level = Health::Good;   // Good = OK, Caution/Bad colour the row
};
std::vector<AttrRow> attr_rows(const Drive & d);

std::wstring utf8_to_w(const std::string & s);
std::string  w_to_utf8(const std::wstring & s);

// Number of events of an ATA attribute (sectors, errors), -1 if this attribute does not count them
int64_t attr_count(const json & attr);

// Serial numbers and other unique IDs (WWN, EUI-64) are hidden in everything that is shown or saved
extern bool g_hide_serials;
std::wstring shown_serial(const Drive & d);
std::string  shown_text(const Drive & d);     // d.text
json         shown_json(const Drive & d);     // d.j

// JSON helpers (no exceptions for missing keys)
const json * jget(const json & j, std::initializer_list<const char *> path);
int64_t jint(const json & j, std::initializer_list<const char *> path, int64_t def = -1);
std::string jstr(const json & j, std::initializer_list<const char *> path);
bool jbool(const json & j, std::initializer_list<const char *> path, bool def = false);
