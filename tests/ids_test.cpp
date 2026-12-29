// SPDX-License-Identifier: GPL-3.0-or-later
// Hidden serial numbers, counterfeit drives, drives behind RAID controllers. Usage: ids_test [demo/01 demo/02 ...]
#include <cstdio>
#include <fstream>
#include <sstream>
#include "../src/drive.h"
#include "../src/lang.h"

static int bad = 0;
static void check(const std::string & what, bool ok) { if (!ok) { printf("FAILED: %s\n", what.c_str()); bad++; } }
static std::string load(const std::string & f) { std::ifstream i(f, std::ios::binary); std::stringstream s; s << i.rdbuf(); return s.str(); }

static Drive nvme(const char * model, const char * fw, int vid)
{
  Drive d;
  d.j = { { "model_name", model }, { "firmware_version", fw }, { "device", { { "protocol", "NVMe" }, { "type", "nvme" } } },
          { "smart_status", { { "passed", true } } }, { "smart_support", { { "available", true } } } };
  if (vid)
    d.j["nvme_pci_vendor"] = { { "id", vid } };
  analyze_drive(d);
  return d;
}

int main(int argc, char ** argv)
{
  set_language(L_EN);
  for (int i = 1; i < argc; i++) {
    Drive d;
    d.j = json::parse(load(std::string(argv[i]) + ".json"));
    d.text = load(std::string(argv[i]) + ".txt");
    analyze_drive(d);
    const std::string serial = w_to_utf8(d.serial);
    g_hide_serials = false;
    check(std::string(argv[i]) + ": unchanged", !serial.empty() && shown_text(d) == d.text && shown_json(d) == d.j);
    g_hide_serials = true;
    const std::string t = shown_text(d), j = shown_json(d).dump();
    for (const std::string & id : { serial, std::string("0000000000"), std::string("\"wwn\""), std::string("\"eui64\"") })
      check(std::string(argv[i]) + ": " + id, t.find(id) == std::string::npos && j.find(id) == std::string::npos);
  }

  Drive s;
  s.j = { { "serial_number", "SASSERIAL" }, { "logical_unit_id", "0x5000c500aabbccdd" },
          { "scsi_sas_port_0", { { "phy_0", { { "sas_address", "0x5000c500aabbccde" }, { "attached_sas_address", "0x500605b0deadbeef" } } } } } };
  s.text = "Serial number:        SASSERIAL\n    SAS address = 0x5000c500aabbccde\n    attached SAS address = 0x500605b0deadbeef\n";
  analyze_drive(s);
  g_hide_serials = true;
  const std::string all = shown_json(s).dump() + shown_text(s);
  for (const char * id : { "SASSERIAL", "5000c500", "500605b0" })
    check(std::string("SAS: ") + id, all.find(id) == std::string::npos);
  g_hide_serials = false;

  check("genuine Samsung", nvme("Samsung SSD 990 PRO 2TB", "4B2QJXD7", 0x144d).findings.empty());
  check("counterfeit firmware", nvme("Samsung SSD 990 PRO 2TB", "8888888", 0x144d).health == Health::Caution);
  check("counterfeit vendor", nvme("Samsung SSD 990 PRO 2TB", "4B2QJXD7", 0x1e4b).health == Health::Caution);
  check("vendor unknown", nvme("SAMSUNG MZVL2", "X", 0).findings.empty());
  check("not Samsung", nvme("WD_BLACK", "X", 0x15b7).findings.empty());

  Drive r;
  r.dev_name = "/dev/bus/1";
  r.dev_type = "sat+megaraid,8";
  r.protocol = "ATA";
  r.j = { { "model_name", "X" }, { "ata_smart_data", { { "capabilities", { { "self_tests_supported", true } } } } } };
  analyze_drive(r);
  check("RAID name", r.name() == L"MegaRAID 1:8");
  check("RAID is not USB", !r.is_usb);
  check("RAID self-test", !r.selftest_supported);
  // A self-test that somebody else has started: not followed and not aborted behind a RAID controller
  r.j["ata_smart_data"]["self_test"] = { { "status", { { "value", 0xf6 }, { "remaining_percent", 60 } } } };
  analyze_drive(r);
  check("RAID running self-test", !r.selftest.running);
  r.dev_name = "/dev/sda";
  r.dev_type = "ata";
  analyze_drive(r);
  check("running self-test", r.selftest.running);

  printf("%s\n", bad ? "ids_test: FAILED" : "ids_test: all passed");
  return bad ? 1 : 0;
}
