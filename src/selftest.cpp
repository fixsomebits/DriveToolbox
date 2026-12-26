// SPDX-License-Identifier: GPL-3.0-or-later
// DriveToolbox - drive information and S.M.A.R.T. status
// Copyright (c) 2026 Markus Debus
//
// State of a self-test and what to conclude from the answers of the drive.

#include "selftest.h"
#include <algorithm>
#include "drive.h"

SelfTestSnap selftest_snap(const json & j)
{
  SelfTestSnap s;
  const json * t = nullptr;
  size_t max = 21;
  if (jget(j, { "nvme_self_test_log", "current_self_test_operation" })) {
    s.ok = s.has_log = true;
    s.running = jint(j, { "nvme_self_test_log", "current_self_test_operation", "value" }, 0) != 0;
    s.percent = (int)jint(j, { "nvme_self_test_log", "current_self_test_completion_percent" }, -1);
    t = jget(j, { "nvme_self_test_log", "table" });
    max = 20;
  }
  else if (jget(j, { "ata_smart_data", "self_test", "status", "value" })) {
    s.ok = true;
    s.status = jint(j, { "ata_smart_data", "self_test", "status", "value" }, 0);
    s.running = (s.status >> 4) == 0xf;
    const int64_t rem = jint(j, { "ata_smart_data", "self_test", "status", "remaining_percent" }, -1);
    s.percent = rem >= 0 ? (int)(100 - rem) : -1;
    s.has_log = jget(j, { "ata_smart_self_test_log" }) != nullptr;
    t = jget(j, { "ata_smart_self_test_log", "standard", "table" });
    if (!t)
      t = jget(j, { "ata_smart_self_test_log", "extended", "table" });
    s.result = jstr(j, { "ata_smart_data", "self_test", "status", "string" });
  }
  if (t && t->is_array() && !t->empty()) {
    s.log = t->dump(-1, ' ', false, json::error_handler_t::replace);
    s.full = t->size() >= max && std::all_of(t->begin(), t->end(), [&](const json & e) { return e == (*t)[0]; });
    s.result = jstr((*t)[0], { "self_test_result", "string" });
    if (s.result.empty())
      s.result = jstr((*t)[0], { "status", "string" });
  }
  return s;
}

static StText outcome(const SelfTestState & st, const SelfTestSnap & now)
{
  if (!now.has_log)
    // Without a log only the status is left. It does not tell "passed" from "never run"
    return st.seen || (st.before.ok && now.status != st.before.status) ? StText::Done : StText::NotRun;
  if (!st.before.ok || !st.before.has_log)
    return st.seen ? StText::Done : StText::NoResult;
  if (now.log != st.before.log)
    return StText::Done;
  if (st.seen)
    return now.full ? StText::Done : StText::NoResult;
  return StText::NotRun;
}

bool selftest_step(SelfTestState & st, const SelfTestSnap & now)
{
  if (!now.ok) {
    // A drive that is busy may miss a question. That does not mean that the test is over
    if (++st.silent < 6)
      return false;
    st.running = false;
    st.text = StText::NoAnswer;
    return true;
  }
  st.silent = 0;
  if (now.running) {
    st.seen = true;
    if (!st.before.ok)
      st.before = now;                          // no entry yet as long as the test is running
    st.percent_done = now.percent;
    return false;
  }
  const StText o = outcome(st, now);
  // Some drives need a moment until they report the test
  if (!st.seen && o != StText::Done && ++st.idle < 3)
    return false;
  st.running = false;
  st.text = o;
  st.result = o == StText::Done ? now.result : "";
  if (o == StText::Done && st.result.empty())
    st.text = StText::NoResult;
  return true;
}

void selftest_adopt(SelfTestState & st, const SelfTestSnap & now)
{
  const int id = st.id + 1;
  st = SelfTestState();
  st.id = id;
  st.running = st.seen = true;
  st.percent_done = now.percent;
  st.text = StText::Started;
  // st.before comes from the first poll: this data may be from another question with a longer log
}
