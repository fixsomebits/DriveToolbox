// SPDX-License-Identifier: GPL-3.0-or-later
// DriveToolbox - drive information and S.M.A.R.T. status
// Copyright (c) 2026 Markus Debus
//
// State of a self-test and what to conclude from the answers of the drive.

#pragma once

#include <cstdint>
#include <string>
#include "third_party/json.hpp"

// What "smartctl -c -l selftest -j" says at one moment. Only answers to the same question can be compared
struct SelfTestSnap {
  bool ok = false;          // the drive has told whether a test is running
  bool running = false;
  int  percent = -1;        // done, -1: unknown
  bool has_log = false;
  bool full = false;        // full of equal entries: a new one makes no difference
  int64_t status = -1;      // ATA: self-test execution status
  std::string log;          // table of the log as text
  std::string result;       // of the last test
};

enum class StText { None, Starting, Started, Aborted, Done, NotRun, NoResult, NoAnswer };

struct SelfTestState {
  bool running = false;
  bool starting = false;    // smartctl has been asked to start it
  bool rereading = false;   // over, the drive is being read again
  bool seen = false;        // the drive itself has reported a running test
  int  percent_done = -1;   // -1: unknown
  int  silent = 0;          // questions in a row without an answer
  int  idle = 0;            // answers "no test is running" before the test has been seen
  int  id = 0;              // number of the test, to recognize answers about the one before
  SelfTestSnap before;      // before the start
  StText text = StText::None;
  std::string result;       // for StText::Done

  bool active() const { return running || starting || rereading; }
};

SelfTestSnap selftest_snap(const nlohmann::json & j);

// The next answer of the drive. Returns true if the test is over: st.text and st.result tell the outcome
bool selftest_step(SelfTestState & st, const SelfTestSnap & now);

// A running test that was not started here
void selftest_adopt(SelfTestState & st, const SelfTestSnap & now);
