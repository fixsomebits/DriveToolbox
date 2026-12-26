// SPDX-License-Identifier: GPL-3.0-or-later
// DriveToolbox - drive information and S.M.A.R.T. status
// Copyright (c) 2026 Markus Debus
//
// Formatting helpers and process execution.

#pragma once

#include <string>
#include <vector>
#include <cstdint>

// Replace {0}, {1}, ... in fmt
std::wstring fmt(const wchar_t * f, const std::vector<std::wstring> & args);
inline std::wstring fmt(const wchar_t * f, const std::wstring & a0) { return fmt(f, std::vector<std::wstring>{a0}); }
inline std::wstring fmt(const wchar_t * f, const std::wstring & a0, const std::wstring & a1) { return fmt(f, std::vector<std::wstring>{a0, a1}); }

std::wstring fmt_int(int64_t v);                 // thousands separator of UI language
std::wstring fmt_dec(double v, int decimals);    // decimal separator of UI language
std::wstring fmt_bytes(int64_t bytes);           // 512 GB, 1.02 TB (decimal units)
std::wstring fmt_capacity(uint64_t bytes);       // rounded like vendors (256 GB, 1 TB)

// Run a program, capture stdout (and stderr), wait for exit.
// Returns false if the process could not be started.
bool run_process(const std::wstring & exe, const std::wstring & args,
                 std::string & output, unsigned & exit_code, unsigned timeout_ms = 120000,
                 const std::wstring & folder = L"");   // folder: working directory

std::wstring exe_dir();
std::wstring computer_name();
std::wstring now_string(bool for_filename);
std::string  html_escape(const std::string & s);
std::wstring quote_arg(const std::wstring & s);

// Opens a link or file with the normal rights of the user
struct HWND__;
void open_for_user(HWND__ * owner, const std::wstring & what);
