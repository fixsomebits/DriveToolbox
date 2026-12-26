// SPDX-License-Identifier: GPL-3.0-or-later
// What is concluded from the answers of a drive during a self-test
#include <cstdio>
#include "../src/drive.h"

static int bad = 0, n = 0;
static void check(const char * what, bool ok) { n++; if (!ok) { printf("FAILED: %s\n", what); bad++; } }

static json nvme(int op, int entries, int hours = 5)
{
  json t = json::array();
  for (int i = 0; i < entries; i++)
    t.push_back({ { "self_test_result", { { "value", 0 }, { "string", "ok" } } }, { "power_on_hours", hours } });
  json j = { { "nvme_self_test_log", { { "current_self_test_operation", { { "value", op } } } } } };
  if (op) j["nvme_self_test_log"]["current_self_test_completion_percent"] = 7;
  if (entries) j["nvme_self_test_log"]["table"] = t;
  return j;
}
static json ata(int status, const char * text, int entries = -1)
{
  json j = { { "ata_smart_data", { { "self_test", { { "status", { { "value", status }, { "string", text } } } } } } } };
  if (entries >= 0) j["ata_smart_self_test_log"]["standard"]["count"] = entries;
  for (int i = 0; i < entries; i++)
    j["ata_smart_self_test_log"]["standard"]["table"].push_back({ { "status", { { "value", 0 }, { "string", "log ok" } } } });
  return j;
}
static SelfTestState start(const json & before)
{
  SelfTestState s; s.running = true; s.before = selftest_snap(before); return s;
}
// Number of answers until the end, 0: not over
static int run(SelfTestState & s, std::initializer_list<json> answers)
{
  int i = 0;
  for (auto & a : answers) { i++; if (selftest_step(s, selftest_snap(a))) return i; }
  return 0;
}

int main()
{
  const json none = json::object();
  { auto s = start(nvme(0, 1)); check("NVMe, normal", run(s, { nvme(1, 1), nvme(1, 1), nvme(0, 2) }) == 3 && s.text == StText::Done && s.result == "ok" && !s.running); }
  { auto s = start(nvme(0, 1)); check("NVMe, not run", run(s, { nvme(0, 1), nvme(0, 1), nvme(0, 1) }) == 3 && s.text == StText::NotRun); }
  { auto s = start(nvme(0, 0)); check("NVMe, empty log, not run", run(s, { nvme(0, 0), nvme(0, 0), nvme(0, 0) }) == 3 && s.text == StText::NotRun); }
  { auto s = start(nvme(0, 1)); check("NVMe, reported late", run(s, { nvme(0, 1), nvme(0, 1), nvme(1, 1), nvme(0, 2) }) == 4 && s.text == StText::Done); }
  { auto s = start(nvme(0, 1)); check("NVMe, very short", run(s, { nvme(0, 2) }) == 1 && s.text == StText::Done); }
  { auto s = start(nvme(0, 1)); check("NVMe, ran without entry", run(s, { nvme(1, 1), nvme(0, 1) }) == 2 && s.text == StText::NoResult); }
  { auto s = start(nvme(0, 20)); check("NVMe, full log of equal entries", run(s, { nvme(1, 20), nvme(0, 20) }) == 2 && s.text == StText::Done); }
  { auto s = start(nvme(0, 1)); check("missed answers", run(s, { nvme(1, 1), none, none, none, none, none, nvme(1, 1), none, nvme(0, 2) }) == 9 && s.text == StText::Done); }
  { auto s = start(nvme(0, 1)); check("no answer any more", run(s, { nvme(1, 1), none, none, none, none, none, none }) == 7 && s.text == StText::NoAnswer); }
  { auto s = start(none); check("nothing known before, not seen", run(s, { nvme(0, 1), nvme(0, 1), nvme(0, 1) }) == 3 && s.text == StText::NoResult); }
  { auto s = start(ata(0, "ok")); check("ATA without log, not run", run(s, { ata(0, "ok"), ata(0, "ok"), ata(0, "ok") }) == 3 && s.text == StText::NotRun); }
  { auto s = start(ata(0x79, "read failure")); check("ATA without log, old failure is not new", run(s, { ata(0x79, "read failure"), ata(0x79, "read failure"), ata(0x79, "read failure") }) == 3 && s.text == StText::NotRun); }
  { auto s = start(ata(0, "ok")); check("ATA without log, ran", run(s, { ata(0xf9, "running"), ata(0, "ok") }) == 2 && s.text == StText::Done && s.result == "ok"); }
  { auto s = start(ata(0, "ok")); check("ATA without log, new failure", run(s, { ata(0x79, "read failure") }) == 1 && s.text == StText::Done && s.result == "read failure"); }
  { auto s = start(ata(0, "ok", 0)); check("ATA, first entry", run(s, { ata(0xf5, "running", 0), ata(0, "ok", 1) }) == 2 && s.text == StText::Done && s.result == "log ok"); }
  { SelfTestState s; s.id = 4; selftest_adopt(s, selftest_snap(nvme(1, 2))); check("started elsewhere", s.running && s.seen && s.id == 5 && s.percent_done == 7 && run(s, { nvme(1, 2), nvme(0, 2) }) == 2 && s.text == StText::NoResult); }
  { json a = nvme(0, 20), b = nvme(1, 20); for (auto * x : { &a, &b }) (*x)["nvme_self_test_log"]["table"][3]["power_on_hours"] = 4;
    auto s = start(a); check("NVMe, full log, ran without entry", run(s, { b, a }) == 2 && s.text == StText::NoResult); }
  { auto s = start(ata(0, "ok")); check("ATA, log not readable before", run(s, { ata(0, "ok", 2), ata(0, "ok", 2), ata(0, "ok", 2) }) == 3 && s.text == StText::NoResult); }
  printf(bad ? "%d of %d FAILED\n" : "selftest_test: all passed\n", bad, n);
  return bad != 0;
}
