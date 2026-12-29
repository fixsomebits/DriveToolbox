// SPDX-License-Identifier: GPL-3.0-or-later
// DriveToolbox - drive information and S.M.A.R.T. status
// Copyright (c) 2026 Markus Debus
//
// Data model and health evaluation.
//
// Health levels (similar to common tools):
//   Bad     - S.M.A.R.T. overall status failed, attribute below threshold now,
//             NVMe critical warning (spare, reliability, read-only, backup),
//             spare below threshold, last self-test failed with an error
//   Caution - reallocated, pending or uncorrectable sectors, attribute below
//             threshold in the past, media errors, wear >= 90 %, temperature
//             at or above the warning threshold
//   Unknown - device could not be read or S.M.A.R.T. is not available
//   Good    - otherwise (informational findings do not change the level)

#include <windows.h>
#include <algorithm>
#include <cstring>
#include "drive.h"
#include "lang.h"
#include "util.h"

std::wstring utf8_to_w(const std::string & s)
{
  if (s.empty())
    return L"";
  int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
  std::wstring r(n, 0);
  MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &r[0], n);
  return r;
}

std::string w_to_utf8(const std::wstring & s)
{
  if (s.empty())
    return "";
  int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0, nullptr, nullptr);
  std::string r(n, 0);
  WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), &r[0], n, nullptr, nullptr);
  return r;
}

const json * jget(const json & j, std::initializer_list<const char *> path)
{
  const json * p = &j;
  for (const char * k : path) {
    if (!p->is_object())
      return nullptr;
    auto it = p->find(k);
    if (it == p->end())
      return nullptr;
    p = &*it;
  }
  return p;
}

int64_t jint(const json & j, std::initializer_list<const char *> path, int64_t def)
{
  const json * p = jget(j, path);
  if (!p)
    return def;
  if (p->is_number_unsigned()) {              // first, because unsigned numbers are integers, too
    uint64_t u = p->get<uint64_t>();
    return (u > (uint64_t)INT64_MAX) ? INT64_MAX : (int64_t)u;
  }
  if (p->is_number_integer())
    return p->get<int64_t>();
  if (p->is_number_float()) {
    double v = p->get<double>();
    return v >= -9e18 && v <= 9e18 ? (int64_t)v : def;
  }
  return def;
}

std::string jstr(const json & j, std::initializer_list<const char *> path)
{
  const json * p = jget(j, path);
  return (p && p->is_string()) ? p->get<std::string>() : std::string();
}

bool jbool(const json & j, std::initializer_list<const char *> path, bool def)
{
  const json * p = jget(j, path);
  return (p && p->is_boolean()) ? p->get<bool>() : def;
}

static std::wstring trim(const std::wstring & s)
{
  size_t a = s.find_first_not_of(L" \t\r\n"), b = s.find_last_not_of(L" \t\r\n");
  return (a == std::wstring::npos) ? L"" : s.substr(a, b - a + 1);
}

std::wstring Drive::raid_name() const
{
  static const struct { const char * type; const wchar_t * name; } types[] = { { "megaraid,", L"MegaRAID" }, { "vroc,", L"VROC" } };
  for (const auto & t : types) {
    const size_t p = dev_type.find(t.type);       // "megaraid,8" or "sat+megaraid,8"
    if (p == std::string::npos || dev_name.compare(0, 9, "/dev/bus/"))
      continue;
    return std::wstring(t.name) + L" " + utf8_to_w(dev_name.substr(9) + ":" + dev_type.substr(p + strlen(t.type)));
  }
  return L"";
}

std::wstring Drive::name() const
{
  if (behind_raid())
    return raid_name();
  return disk_no >= 0 ? fmt(tr(S_DISK), std::to_wstring(disk_no)) : utf8_to_w(dev_name);
}

std::wstring Drive::name_letters() const
{
  return name() + (letters.empty() ? L"" : L" (" + letters + L")");
}

std::wstring Drive::smartctl_name() const { return utf8_to_w(dev_name + "  (-d " + dev_type + ")"); }

std::wstring Drive::type_label() const
{
  const wchar_t * dash = current_language() == L_DE || current_language() == L_NL ? L"-" : L" ";
  std::wstring kind;
  if (is_nvme())
    kind = std::wstring(L"NVMe") + dash + L"SSD";
  else if (protocol == "SCSI")
    kind = L"SCSI/SAS";
  else if (rotation_rate == 0)
    kind = L"SSD";
  else if (rotation_rate > 0)
    kind = L"HDD";
  else
    kind = L"ATA";
  if (is_usb)
    return L"USB · " + kind;
  if (is_ata() && rotation_rate >= 0)
    return std::wstring(L"SATA") + dash + kind;
  return kind;
}

// Optical drives (CD/DVD/BD) have no S.M.A.R.T. data worth showing.
// - SCSI/USB: smartctl reports the peripheral device type (5 = CD/DVD).
// - ATA (ATAPI "packet" devices, e.g. via CSMI): smartctl has no JSON field
//   for this, but such devices report no capacity and no SMART support. To
//   not hide a disk that could not be read properly, the model name must
//   also look like an optical drive.
bool is_optical_drive(const Drive & d)
{
  if (jint(d.j, { "device_type", "scsi_value" }, -1) == 5)
    return true;
  if (d.protocol != "ATA" || d.capacity_bytes || jbool(d.j, { "smart_support", "available" }))
    return false;
  std::wstring m = d.model;
  for (auto & c : m)
    c = towupper(c);
  static const wchar_t * const keys[] = { L"DVD", L"CD-R", L"CDRW", L"CD-ROM", L"CDROM", L"BD-R", L"BDRW", L"BD-ROM", L"BLU-RAY", L"BLURAY" };
  for (const wchar_t * k : keys)
    if (m.find(k) != std::wstring::npos)
      return true;
  return false;
}

int life_left(const Drive & d)
{
  if (d.endurance_used < 0)
    return -1;
  return std::max(0, 100 - d.endurance_used);
}

static void add(Drive & d, Health level, const std::wstring & text)
{
  d.findings.push_back({ level, text });
  if (level != Health::Good && (int)level > (int)d.health)
    d.health = level;
}

static void extract(Drive & d)
{
  const json & j = d.j;
  d.model = trim(utf8_to_w(jstr(j, { "model_name" })));
  if (d.model.empty()) {
    // SCSI: vendor + product
    std::wstring v = trim(utf8_to_w(jstr(j, { "scsi_vendor" })));
    std::wstring p = trim(utf8_to_w(jstr(j, { "scsi_product" })));
    d.model = trim(v + L" " + p);
  }
  d.family   = trim(utf8_to_w(jstr(j, { "model_family" })));
  d.serial   = trim(utf8_to_w(jstr(j, { "serial_number" })));
  d.firmware = trim(utf8_to_w(jstr(j, { "firmware_version" })));
  if (d.firmware.empty())
    d.firmware = trim(utf8_to_w(jstr(j, { "scsi_revision" })));

  int64_t cap = jint(j, { "user_capacity", "bytes" }, 0);
  d.capacity_bytes = cap > 0 ? (uint64_t)cap : 0;

  if (d.protocol.empty())
    d.protocol = jstr(j, { "device", "protocol" });
  std::string type = jstr(j, { "device", "type" });
  if (!type.empty())
    d.dev_type = type;
  // "sat" is mostly a SATA drive in a USB adapter, but RAID and SAS controllers use it as well. Ask Windows
  bool sat = d.dev_type.compare(0, 3, "sat") == 0 && !d.behind_raid() && (d.bus < 0 || d.bus == BusTypeUsb || d.bus == BusTypeUnknown);
  d.is_usb = (sat || d.bus == BusTypeUsb || d.dev_type.compare(0, 3, "usb") == 0 || d.dev_type.compare(0, 3, "snt") == 0);

  d.rotation_rate = (int)jint(j, { "rotation_rate" }, d.is_nvme() ? 0 : -1);

  // Interface
  if (d.is_nvme()) {
    std::string v = jstr(j, { "nvme_version", "string" });
    d.interface_str = L"NVMe" + (v.empty() ? L"" : L" " + utf8_to_w(v));
  }
  else if (d.is_ata()) {
    std::string sv = jstr(j, { "sata_version", "string" });
    std::string sp = jstr(j, { "interface_speed", "current", "string" });
    std::wstring s = utf8_to_w(sv.empty() ? std::string("ATA") : sv);
    if (!sp.empty())
      s += L" · " + utf8_to_w(sp);
    d.interface_str = s;
  }
  else {
    d.interface_str = utf8_to_w(d.protocol);
  }
  if (d.behind_raid())
    d.interface_str = L"RAID · " + d.interface_str;
  if (d.is_usb)
    d.interface_str = L"USB (" + utf8_to_w(d.dev_type) + L") · " + d.interface_str;

  d.temperature = (int)jint(j, { "temperature", "current" }, -1);
  d.temp_warn = (int)jint(j, { "nvme_composite_temperature_threshold", "warning" }, -1);
  d.temp_crit = (int)jint(j, { "nvme_composite_temperature_threshold", "critical" }, -1);
  if (d.temp_warn < 0)
    d.temp_warn = (int)jint(j, { "temperature", "op_limit_max" }, -1);
  if (d.temp_crit < 0)
    d.temp_crit = (int)jint(j, { "temperature", "critical_limit_max" }, -1);
  if (d.temp_warn <= 0)
    d.temp_warn = (int)jint(j, { "temperature", "drive_trip" }, -1);  // SCSI/SAS
  if (d.temp_warn <= 0 && d.rotation_rate > 0)
    d.temp_warn = 55; // typical maximum for HDDs if the drive reports none

  d.power_on_hours = jint(j, { "power_on_time", "hours" }, -1);
  d.power_cycles = jint(j, { "power_cycle_count" }, -1);

  int64_t wu = jint(j, { "host_writes", "units" }, -1), wb = jint(j, { "host_writes", "bytes_per_unit" }, -1);
  int64_t ru = jint(j, { "host_reads", "units" }, -1),  rb = jint(j, { "host_reads", "bytes_per_unit" }, -1);
  d.bytes_written = (wu >= 0 && wb > 0) ? wu * wb : -1;
  d.bytes_read    = (ru >= 0 && rb > 0) ? ru * rb : -1;

  d.endurance_used  = (int)jint(j, { "endurance_used", "current_percent" }, -1);
  d.spare           = (int)jint(j, { "spare_available", "current_percent" }, -1);
  d.spare_threshold = (int)jint(j, { "spare_available", "threshold_percent" }, -1);

  if (d.is_nvme()) {
    d.selftest_supported = jbool(j, { "nvme_optional_admin_commands", "self_test" });
    d.selftest_short_min = 2; // NVMe: short self-test takes at most 2 minutes
  }
  else {
    d.selftest_supported = jbool(j, { "ata_smart_data", "capabilities", "self_tests_supported" });
    d.selftest_short_min = (int)jint(j, { "ata_smart_data", "self_test", "polling_minutes", "short" }, -1);
    d.selftest_long_min  = (int)jint(j, { "ata_smart_data", "self_test", "polling_minutes", "extended" }, -1);
    d.selftest_no_log    = d.selftest_supported && !jget(j, { "ata_smart_self_test_log" });
  }

  // Controllers may drop a drive from the array if it does not answer in time, and VROC does not pass it on
  if (d.behind_raid())
    d.selftest_supported = false;

  // Running self-test
  d.selftest = SelfTestState();
  const SelfTestSnap snap = selftest_snap(j);
  if (snap.running && !d.behind_raid())           // there it could only be aborted, and these drives are only read
    selftest_adopt(d.selftest, snap);
}

int64_t attr_count(const json & a)
{
  // Manufacturers use the same number for different things. The drive database knows the name
  std::string name = jstr(a, { "name" });
  for (const char * k : { "Host_", "Not_In_Use", "Sectors_Tot", "Unknown" })
    if (name.find(k) != std::string::npos)
      return -1;
  // The raw value may contain more than the count, e.g. "0 (2 0)" or "3/1250" (errors/sectors). smartctl
  // knows the format and puts the count first
  std::string s = jstr(a, { "raw", "string" });
  size_t n = 0;
  while (n < s.size() && n < 18 && isdigit((unsigned char)s[n]))
    n++;
  if (n && !(n == 1 && s[0] == '0' && s.size() > 1 && s[1] == 'x'))
    return strtoll(s.substr(0, n).c_str(), nullptr, 10);
  return jint(a, { "raw", "value" }, 0);
}

static int64_t ata_count(const json & j, int id)
{
  const json * t = jget(j, { "ata_smart_attributes", "table" });
  if (t && t->is_array())
    for (const auto & a : *t)
      if (jint(a, { "id" }, -1) == id)
        return attr_count(a);
  return -1;
}

static void evaluate(Drive & d)
{
  const json & j = d.j;
  d.health = Health::Good;
  d.findings.clear();

  if (!d.read_ok) {
    std::string msg;
    const json * m = jget(j, { "smartctl", "messages" });
    if (m && m->is_array() && !m->empty())
      msg = jstr((*m)[0], { "string" });
    if (msg.empty())
      msg = "smartctl, exit status " + std::to_string(d.exit_status);
    d.health = Health::Unknown;
    d.findings.push_back({ Health::Unknown, fmt(tr(S_R_READ_FAILED), utf8_to_w(msg)) });
    return;
  }

  const json * ss = jget(j, { "smart_status", "passed" });
  if (ss && !ss->is_boolean())
    ss = nullptr;
  // smartctl calls every critical warning of an NVMe drive a failure. Too hot is not a reason to throw it away
  const bool only_hot = jint(j, { "nvme_smart_health_information_log", "critical_warning" }, 0) == 0x02;
  bool smart_avail = jbool(j, { "smart_support", "available" }, ss != nullptr);
  if (!ss || !smart_avail) {
    d.health = Health::Unknown;
    d.findings.push_back({ Health::Unknown, tr(S_R_SMART_NA) });
    // Continue: some values may still be available
  }
  else if (!ss->get<bool>() && !only_hot) {
    add(d, Health::Bad, tr(S_R_SMART_FAILED));
  }

  // ATA attributes
  if (const json * t = jget(j, { "ata_smart_attributes", "table" })) {
    if (t->is_array()) {
      for (const auto & a : *t) {
        std::string wf = jstr(a, { "when_failed" });
        std::wstring name = utf8_to_w(jstr(a, { "name" }));
        if (wf == "now")
          add(d, Health::Bad, fmt(tr(S_R_ATTR_NOW), name));
        else if (wf == "past")
          add(d, Health::Caution, fmt(tr(S_R_ATTR_PAST), name));
      }
    }
    static const struct { int id; Health level; StrId text; } counts[] = {
      { 5, Health::Caution, S_R_REALLOC }, { 197, Health::Caution, S_R_PENDING },
      { 198, Health::Caution, S_R_UNCORR }, { 199, Health::Good, S_R_CRC } };
    for (const auto & c : counts) {
      int64_t v = ata_count(j, c.id);
      if (v > 0)
        add(d, c.level, fmt(tr(c.text), fmt_int(v)));
    }
  }

  // SCSI/SAS
  if (d.protocol == "SCSI") {
    int64_t v = jint(j, { "scsi_grown_defect_list" }, 0);
    if (v > 0)
      add(d, Health::Caution, fmt(tr(S_R_REALLOC), fmt_int(v)));
    int64_t e = 0;
    for (const char * k : { "read", "write", "verify" })
      e += std::max<int64_t>(0, std::min<int64_t>(jint(j, { "scsi_error_counter_log", k, "total_uncorrected_errors" }, 0), INT32_MAX));
    if (e > 0)
      add(d, Health::Caution, fmt(tr(S_R_MEDIA_ERR), fmt_int(e)));
    // 3: unknown error, 4..7: failed
    int64_t r = jint(j, { "scsi_self_test_0", "result", "value" }, 0);
    if (r >= 3 && r <= 7)
      add(d, Health::Bad, fmt(tr(S_R_ST_FAILED), utf8_to_w(jstr(j, { "scsi_self_test_0", "result", "string" }))));
  }

  // NVMe health log
  if (const json * h = jget(j, { "nvme_smart_health_information_log" })) {
    int64_t cw = jint(*h, { "critical_warning" }, 0);
    if (cw) {
      static const struct { int bit; StrId s; bool bad; } bits[] = {
        { 0x01, S_CW_SPARE, true }, { 0x02, S_CW_TEMP, false }, { 0x04, S_CW_RELIAB, true },
        { 0x08, S_CW_RO, true }, { 0x10, S_CW_VMB, true }, { 0x20, S_CW_PMR, true } };
      std::wstring txt;
      bool bad = false;
      for (const auto & b : bits) {
        if (cw & b.bit) {
          if (!txt.empty())
            txt += L", ";
          txt += tr(b.s);
          bad |= b.bad;
        }
      }
      if (cw & ~0x3f) {                         // defined after this program was written
        wchar_t hex[24];
        swprintf(hex, 24, L"0x%02llX", (unsigned long long)cw);
        txt += (txt.empty() ? L"" : L", ") + std::wstring(hex);
        bad = true;
      }
      add(d, bad ? Health::Bad : Health::Caution, fmt(tr(S_R_NVME_CRIT), txt));
    }
    int64_t me = jint(*h, { "media_errors" }, 0);
    if (me > 0)
      add(d, Health::Caution, fmt(tr(S_R_MEDIA_ERR), fmt_int(me)));
    int64_t el = jint(*h, { "num_err_log_entries" }, 0);
    if (el > 0)
      add(d, Health::Good, fmt(tr(S_R_ERRLOG), fmt_int(el)));
  }
  else if (d.is_ata()) {
    int64_t el = jint(j, { "ata_smart_error_log", "extended", "count" }, -1);
    if (el < 0)
      el = jint(j, { "ata_smart_error_log", "summary", "count" }, 0);
    if (el > 0)
      add(d, Health::Good, fmt(tr(S_R_ERRLOG), fmt_int(el)));
  }

  // Counterfeit drives: the name is easy to fake, the PCI vendor ID of the controller usually is not
  if (d.is_nvme()) {
    std::wstring m = d.model;
    for (auto & c : m)
      c = towupper(c);
    const int64_t vid = jint(j, { "nvme_pci_vendor", "id" }, 0);
    if (m.find(L"SAMSUNG") != std::wstring::npos && vid > 0 && vid != 0x144D) {
      wchar_t hex[16];
      swprintf(hex, 16, L"0x%04X", (unsigned)vid);
      add(d, Health::Caution, fmt(tr(S_R_FAKE_VENDOR), hex));
    }
    else if (m.find(L"SAMSUNG SSD 990 PRO") != std::wstring::npos && !d.firmware.compare(0, 7, L"8888888"))
      add(d, Health::Caution, fmt(tr(S_R_FAKE_FW), d.firmware));
  }

  // Spare and wear (normalized by smartctl for ATA and NVMe)
  if (d.spare >= 0 && d.spare_threshold > 0 && d.spare < d.spare_threshold)
    add(d, Health::Bad, fmt(tr(S_R_SPARE_LOW), fmt_int(d.spare), fmt_int(d.spare_threshold)));
  if (d.endurance_used >= 100)
    add(d, Health::Caution, fmt(tr(S_R_WEAR_OVER), fmt_int(d.endurance_used)));
  else if (d.endurance_used >= 90)
    add(d, Health::Caution, fmt(tr(S_R_WEAR_HIGH), fmt_int(d.endurance_used)));

  // Temperature
  const bool hot = d.temperature > 0 && d.temp_warn > 0 && d.temperature >= d.temp_warn;
  if (hot)
    add(d, Health::Caution, fmt(tr(S_R_TEMP_HIGH), fmt_int(d.temperature), fmt_int(d.temp_warn)));

  // Last self-test result
  if (d.is_nvme()) {
    const json * t = jget(j, { "nvme_self_test_log", "table" });
    if (t && t->is_array() && !t->empty()) {
      int64_t r = jint((*t)[0], { "self_test_result", "value" }, 0);
      if (r >= 5 && r <= 7) // fatal error, unknown segment failed, segments failed
        add(d, Health::Bad, fmt(tr(S_R_ST_FAILED), utf8_to_w(jstr((*t)[0], { "self_test_result", "string" }))));
    }
  }
  else if (const json * st = jget(j, { "ata_smart_data", "self_test", "status" })) {
    int64_t v = jint(*st, { "value" }, 0);
    // 3..8: fatal, unknown, electrical, servo, read, handling damage
    if (!d.selftest.running && (v >> 4) >= 3 && (v >> 4) <= 8)
      add(d, Health::Bad, fmt(tr(S_R_ST_FAILED), utf8_to_w(jstr(*st, { "string" }))));
  }

  int reasons = 0;
  for (const auto & f : d.findings)
    reasons += f.level == Health::Caution;
  d.only_hot = d.health == Health::Caution && reasons == (hot ? 1 : 0) + (only_hot ? 1 : 0);

  // Keep the most severe findings first
  std::stable_sort(d.findings.begin(), d.findings.end(), [](const Finding & a, const Finding & b) {
    auto rank = [](Health h) { return h == Health::Bad ? 0 : h == Health::Caution ? 1 : h == Health::Unknown ? 2 : 3; };
    return rank(a.level) < rank(b.level);
  });
}

void analyze_drive(Drive & d)
{
  d.exit_status = (int)jint(d.j, { "smartctl", "exit_status" }, d.exit_status);
  // Bit 0: command line, bit 1: device open failed
  d.read_ok = d.j.is_object() && !(d.exit_status & 0x03) &&
              (jget(d.j, { "model_name" }) || jget(d.j, { "scsi_product" }) || jget(d.j, { "serial_number" }));
  extract(d);
  evaluate(d);
}

// ---------------------------------------------------------------------------
// S.M.A.R.T. table

static std::wstring status_text(Health h)
{
  switch (h) {
    case Health::Caution: return tr(S_H_CAUTION);
    case Health::Bad:     return tr(S_H_BAD);
    default:              return tr(S_ATTR_OK);
  }
}

std::vector<AttrRow> attr_rows(const Drive & d)
{
  std::vector<AttrRow> rows;
  const json & j = d.j;
  const std::wstring dash = L"–";

  if (const json * t = jget(j, { "ata_smart_attributes", "table" })) {
    if (!t->is_array())
      return rows;
    for (const auto & a : *t) {
      AttrRow r;
      int id = (int)jint(a, { "id" }, 0);
      std::string wf = jstr(a, { "when_failed" });
      if (wf == "now")
        r.level = Health::Bad;
      else if (wf == "past" || ((id == 5 || id == 197 || id == 198) && attr_count(a) > 0))
        r.level = Health::Caution;
      r.id = std::to_wstring(id);
      r.name = utf8_to_w(jstr(a, { "name" }));
      int64_t v = jint(a, { "value" }, -1), w = jint(a, { "worst" }, -1), th = jint(a, { "thresh" }, -1);
      r.value = v >= 0 ? std::to_wstring(v) : dash;
      r.worst = w >= 0 ? std::to_wstring(w) : dash;
      r.thresh = th >= 0 ? std::to_wstring(th) : dash;
      r.raw = utf8_to_w(jstr(a, { "raw", "string" }));
      r.status = wf == "now" ? tr(S_FAILING_NOW) : wf == "past" ? tr(S_FAILED_PAST) : status_text(r.level);
      rows.push_back(r);
    }
    return rows;
  }

  const json * h = jget(j, { "nvme_smart_health_information_log" });
  if (!h)
    return rows;
  // Field numbers 01..0F as in the NVMe specification order (like CrystalDiskInfo)
  enum Unit { U_HEX, U_TEMP, U_PCT, U_DU, U_NUM, U_HOURS, U_MIN };
  static const struct { const char * key; const char * name; Unit unit; } fields[] = {
    { "critical_warning",          "Critical Warning", U_HEX },
    { "temperature",               "Composite Temperature", U_TEMP },
    { "available_spare",           "Available Spare", U_PCT },
    { "available_spare_threshold", "Available Spare Threshold", U_PCT },
    { "percentage_used",           "Percentage Used", U_PCT },
    { "data_units_read",           "Data Units Read", U_DU },
    { "data_units_written",        "Data Units Written", U_DU },
    { "host_reads",                "Host Read Commands", U_NUM },
    { "host_writes",               "Host Write Commands", U_NUM },
    { "controller_busy_time",      "Controller Busy Time", U_MIN },
    { "power_cycles",              "Power Cycles", U_NUM },
    { "power_on_hours",            "Power On Hours", U_HOURS },
    { "unsafe_shutdowns",          "Unsafe Shutdowns", U_NUM },
    { "media_errors",              "Media and Data Integrity Errors", U_NUM },
    { "num_err_log_entries",       "Error Information Log Entries", U_NUM },
    { "warning_temp_time",         "Warning Comp. Temperature Time", U_MIN },
    { "critical_comp_time",        "Critical Comp. Temperature Time", U_MIN },
  };
  int64_t spare_thr = jint(*h, { "available_spare_threshold" }, -1);
  int num = 0;
  for (const auto & f : fields) {
    num++;
    int64_t v = jint(*h, { f.key }, -1);
    if (v < 0)
      continue;
    AttrRow r;
    wchar_t idb[8];
    swprintf(idb, 8, L"%02X", num);
    r.id = idb;
    r.name = utf8_to_w(f.name);
    r.worst = dash;
    r.thresh = dash;
    r.raw = std::to_wstring(v);
    switch (f.unit) {
      case U_HEX: { wchar_t b[16]; swprintf(b, 16, L"0x%02X", (unsigned)v); r.value = b; r.raw = b; break; }
      case U_TEMP: r.value = fmt_int(v) + L" °C"; break;
      case U_PCT: r.value = fmt_int(v) + L" %"; break;
      case U_DU: r.value = fmt_bytes(v * 512000); break;
      case U_HOURS: r.value = fmt_int(v) + L" h"; break;
      case U_MIN: r.value = fmt_int(v) + L" min"; break;
      default: r.value = fmt_int(v);
    }
    // Limits defined by NVMe (or reported by the drive)
    std::string k = f.key;
    if (k == "critical_warning") {
      r.thresh = L"≠ 0x00";
      if (v & ~0x02) r.level = Health::Bad;
      else if (v) r.level = Health::Caution;
    }
    else if (k == "temperature") {
      if (d.temp_warn > 0) {
        r.thresh = L"≥ " + fmt_int(d.temp_warn) + L" °C";
        if (v >= d.temp_warn) r.level = Health::Caution;
      }
    }
    else if (k == "available_spare") {
      if (spare_thr > 0) {
        r.thresh = L"< " + fmt_int(spare_thr) + L" %";
        if (v < spare_thr) r.level = Health::Bad;
      }
    }
    else if (k == "percentage_used") {
      r.thresh = L"≥ 100 %";
      if (v >= 90) r.level = Health::Caution;
    }
    else if (k == "media_errors") {
      r.thresh = L"> 0";
      if (v > 0) r.level = Health::Caution;
    }
    r.status = status_text(r.level);
    rows.push_back(r);
  }
  // Additional temperature sensors (no field number of their own)
  if (const json * ts = jget(*h, { "temperature_sensors" })) {
    if (ts->is_array()) {
      int n = 1;
      for (const auto & t : *ts) {
        if (!t.is_number())
          continue;
        AttrRow r;
        r.id = dash;
        r.name = L"Temperature Sensor " + std::to_wstring(n++);
        r.value = fmt_int(t.get<int64_t>()) + L" °C";
        r.worst = r.thresh = dash;
        r.raw = std::to_wstring(t.get<int64_t>());
        r.status = status_text(r.level);
        rows.push_back(r);
      }
    }
  }
  return rows;
}

// ---------------------------------------------------------------------------
// Hidden serial numbers

bool g_hide_serials = false;
static const char HIDDEN[] = "***";

static std::string without_serial(std::string s, const std::string & serial)
{
  if (serial.size() >= 4)                       // shorter ones would hit anything
    for (size_t p = 0; (p = s.find(serial, p)) != std::string::npos; p += sizeof(HIDDEN) - 1)
      s.replace(p, serial.size(), HIDDEN);
  return s;
}

static std::string raw_serial(const Drive & d) { return w_to_utf8(d.serial); }

std::wstring shown_serial(const Drive & d)
{
  return g_hide_serials && !d.serial.empty() ? utf8_to_w(HIDDEN) : d.serial;
}

std::string shown_text(const Drive & d)
{
  if (!g_hide_serials)
    return d.text;
  // Lines of smartctl with an ID that belongs to this one drive
  static const char * const keys[] = { "Serial Number:", "Serial number:", "LU WWN Device Id:", "Logical Unit id:",
                                       "IEEE EUI-64:", "SAS address =" };
  std::string r;
  for (size_t p = 0; p < d.text.size(); ) {
    size_t e = d.text.find('\n', p);
    e = e == std::string::npos ? d.text.size() : e + 1;
    std::string line = d.text.substr(p, e - p);
    p = e;
    for (const char * k : keys) {
      size_t a = line.find(k);
      if (a == std::string::npos)
        continue;
      a = line.find_first_not_of(' ', a + strlen(k));
      size_t b = line.find_last_not_of(" \r\n");
      if (a != std::string::npos && b != std::string::npos && a <= b)
        line.replace(a, b - a + 1, HIDDEN);
      break;
    }
    r += line;
  }
  return without_serial(r, raw_serial(d));
}

static void hide_ids(json & j, const std::string & serial)
{
  if (j.is_string())
    j = without_serial(j.get<std::string>(), serial);
  else if (j.is_array())
    for (auto & e : j)
      hide_ids(e, serial);
  else if (j.is_object()) {
    for (const char * k : { "wwn", "eui64", "logical_unit_id", "sas_address", "attached_sas_address" })
      j.erase(k);
    for (auto it = j.begin(); it != j.end(); ++it) {
      if (it.key() == "serial_number")
        it.value() = HIDDEN;
      else
        hide_ids(it.value(), serial);
    }
  }
}

json shown_json(const Drive & d)
{
  json j = d.j;
  if (g_hide_serials)
    hide_ids(j, raw_serial(d));
  return j;
}
