// SPDX-License-Identifier: GPL-3.0-or-later
// DriveToolbox - drive information and S.M.A.R.T. status
// Copyright (c) 2026 Markus Debus
//
// Formatting helpers and process execution.

#include <windows.h>
#include <cstdio>
#include <cmath>
#include "util.h"
#include "lang.h"

std::wstring fmt(const wchar_t * f, const std::vector<std::wstring> & args)
{
  std::wstring r;
  for (const wchar_t * p = f; *p; p++) {
    if (p[0] == L'{' && p[1] >= L'0' && p[1] <= L'9' && p[2] == L'}') {
      size_t i = p[1] - L'0';
      if (i < args.size())
        r += args[i];
      p += 2;
      continue;
    }
    r += *p;
  }
  return r;
}

std::wstring fmt_int(int64_t v)
{
  bool neg = v < 0;
  uint64_t u = neg ? (uint64_t)(-(v + 1)) + 1 : (uint64_t)v;
  std::wstring digits = std::to_wstring(u), r;
  wchar_t sep = thousands_sep();
  int n = 0;
  for (size_t i = digits.size(); i-- > 0; ) {
    if (n && n % 3 == 0)
      r.insert(r.begin(), sep);
    r.insert(r.begin(), digits[i]);
    n++;
  }
  return neg ? L"-" + r : r;
}

std::wstring fmt_dec(double v, int decimals)
{
  wchar_t buf[64];
  swprintf(buf, 64, L"%.*f", decimals, v);
  std::wstring s = buf;
  size_t dot = s.find(L'.');
  std::wstring ip = s.substr(0, dot);
  std::wstring r = fmt_int(_wtoi64(ip.c_str()));
  if (ip == L"-0")
    r = L"-0";
  if (dot != std::wstring::npos)
    r += decimal_sep() + s.substr(dot + 1);
  return r;
}

std::wstring fmt_bytes(int64_t bytes)
{
  if (bytes < 0)
    return tr(S_NA);
  static const wchar_t * const units[] = { L"B", L"KB", L"MB", L"GB", L"TB", L"PB" };
  double v = (double)bytes;
  int u = 0;
  while (v >= 1000.0 && u < 5) { v /= 1000.0; u++; }
  int dec = (u == 0) ? 0 : (v < 10 ? 2 : (v < 100 ? 1 : 0));
  return fmt_dec(v, dec) + L" " + units[u];
}

std::wstring fmt_capacity(uint64_t bytes)
{
  if (!bytes)
    return tr(S_NA);
  double gb = bytes / 1e9;
  if (gb >= 1000.0) {
    double tb = gb / 1000.0;
    // 1.02 TB -> 1 TB, 1.92 TB stays
    double r = std::round(tb * 10) / 10;
    if (std::fabs(r - std::round(r)) < 0.051)
      return fmt_dec(std::round(r), 0) + L" TB";
    return fmt_dec(r, 1) + L" TB";
  }
  return fmt_dec(std::round(gb), 0) + L" GB";
}

std::wstring quote_arg(const std::wstring & s)
{
  if (!s.empty() && s.find_first_of(L" \t\"") == std::wstring::npos)
    return s;
  // Backslashes are special only in front of a quote, there they count twice
  std::wstring r = L"\"";
  size_t slashes = 0;
  for (wchar_t c : s) {
    if (c == L'"')
      r.append(slashes + 1, L'\\');
    slashes = c == L'\\' ? slashes + 1 : 0;
    r += c;
  }
  r.append(slashes, L'\\');
  return r + L"\"";
}

bool run_process(const std::wstring & exe, const std::wstring & args,
                 std::string & output, unsigned & exit_code, unsigned timeout_ms, const std::wstring & folder)
{
  output.clear();
  exit_code = (unsigned)-1;

  SECURITY_ATTRIBUTES sa = { sizeof(sa), nullptr, TRUE };
  HANDLE rd = nullptr, wr = nullptr;
  if (!CreatePipe(&rd, &wr, &sa, 0))
    return false;
  SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);

  // Only the pipe handle may be inherited. Without the handle list, a process
  // started at the same time by another thread would inherit this pipe too,
  // and reading would not end until that other process has ended.
  SIZE_T attr_size = 0;
  InitializeProcThreadAttributeList(nullptr, 1, 0, &attr_size);
  std::vector<char> attr_buf(attr_size);
  auto attrs = (LPPROC_THREAD_ATTRIBUTE_LIST)attr_buf.data();
  bool have_attrs = InitializeProcThreadAttributeList(attrs, 1, 0, &attr_size) &&
                    UpdateProcThreadAttribute(attrs, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, &wr, sizeof(wr), nullptr, nullptr);

  STARTUPINFOEXW si = {};
  si.StartupInfo.cb = have_attrs ? sizeof(si) : sizeof(si.StartupInfo);
  si.StartupInfo.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
  si.StartupInfo.wShowWindow = SW_HIDE;
  si.StartupInfo.hStdOutput = wr;
  si.StartupInfo.hStdError = wr;
  si.StartupInfo.hStdInput = nullptr;
  si.lpAttributeList = have_attrs ? attrs : nullptr;

  std::wstring cmd = quote_arg(exe) + L" " + args;
  std::vector<wchar_t> cmdbuf(cmd.begin(), cmd.end());
  cmdbuf.push_back(0);

  PROCESS_INFORMATION pi = {};
  BOOL ok = CreateProcessW(exe.c_str(), cmdbuf.data(), nullptr, nullptr, TRUE,
                           CREATE_NO_WINDOW | (have_attrs ? EXTENDED_STARTUPINFO_PRESENT : 0),
                           nullptr, folder.empty() ? nullptr : folder.c_str(), &si.StartupInfo, &pi);
  if (have_attrs)
    DeleteProcThreadAttributeList(attrs);
  CloseHandle(wr);
  if (!ok) {
    CloseHandle(rd);
    return false;
  }

  // Read until the pipe is closed (process ended)
  char buf[16384];
  DWORD n = 0;
  const size_t MAX_OUTPUT = 64 << 20;           // a healthy smartctl prints some 10 KB
  DWORD start = GetTickCount();
  for (;;) {
    if (GetTickCount() - start > timeout_ms || output.size() > MAX_OUTPUT) {
      TerminateProcess(pi.hProcess, 1);
      break;
    }
    DWORD avail = 0;
    if (!PeekNamedPipe(rd, nullptr, 0, nullptr, &avail, nullptr))
      break; // pipe closed
    if (avail) {
      if (!ReadFile(rd, buf, sizeof(buf), &n, nullptr) || !n)
        break;
      output.append(buf, n);
      continue;
    }
    if (WaitForSingleObject(pi.hProcess, 20) == WAIT_OBJECT_0) {
      // Drain remaining data
      while (PeekNamedPipe(rd, nullptr, 0, nullptr, &avail, nullptr) && avail &&
             ReadFile(rd, buf, sizeof(buf), &n, nullptr) && n)
        output.append(buf, n);
      break;
    }
  }
  WaitForSingleObject(pi.hProcess, 5000);
  DWORD code = 0;
  GetExitCodeProcess(pi.hProcess, &code);
  exit_code = code;
  CloseHandle(pi.hProcess);
  CloseHandle(pi.hThread);
  CloseHandle(rd);
  return true;
}

std::wstring exe_dir()
{
  wchar_t path[MAX_PATH * 2];
  DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH * 2);
  std::wstring s(path, n);
  size_t p = s.find_last_of(L"\\/");
  return (p == std::wstring::npos) ? L"." : s.substr(0, p);
}

std::wstring computer_name()
{
  wchar_t buf[MAX_COMPUTERNAME_LENGTH + 2];
  DWORD n = MAX_COMPUTERNAME_LENGTH + 1;
  if (!GetComputerNameW(buf, &n))
    return L"PC";
  return std::wstring(buf, n);
}

std::wstring now_string(bool for_filename)
{
  SYSTEMTIME t;
  GetLocalTime(&t);
  wchar_t buf[64];
  if (for_filename)
    swprintf(buf, 64, L"%04u%02u%02u-%02u%02u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute);
  else
    swprintf(buf, 64, L"%04u-%02u-%02u %02u:%02u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute);
  return buf;
}

std::string html_escape(const std::string & s)
{
  std::string r;
  for (char c : s) {
    switch (c) {
      case '&': r += "&amp;"; break;
      case '<': r += "&lt;"; break;
      case '>': r += "&gt;"; break;
      case '"': r += "&quot;"; break;
      default: r += c;
    }
  }
  return r;
}
