// SPDX-License-Identifier: GPL-3.0-or-later
// DriveToolbox - drive information and S.M.A.R.T. status
// Copyright (c) 2026 Markus Debus
//
// Main window. Requires administrator rights (smartctl opens the drives).
//
// Command line:
//   DriveToolbox.exe [--demo <folder>] [--export <file>]
//   --demo: show smartctl -x -j outputs (*.json) from a folder instead of
//           reading the drives (for screenshots and tests)
//   --export: read all drives, save them to <file> (format by extension:
//           .html, .txt, .json, .csv) and exit; exit code 0 = success
//   --update-drivedb: update the drive database of smartctl and exit;
//           exit code 0 = up to date now

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <commdlg.h>
#include <shellapi.h>
#include <uxtheme.h>
#include <winioctl.h>
#include <algorithm>
using std::min;
using std::max;
#include <gdiplus.h>
#include <atomic>
#include <cmath>
#include <memory>
#include <thread>
#include <map>
#include <fstream>
#include <sstream>
#include <mutex>
#include <set>

#include "drive.h"
#include "drivedb.h"
#include "export.h"
#include "lang.h"
#include "util.h"
#include "version.h"
#include "resource.h"

// ---------------------------------------------------------------------------
// Constants

enum {
  IDC_BTN_REFRESH = 101, IDC_BTN_SAVE, IDC_BTN_OPTIONS, IDC_BTN_LANG, IDC_BTN_ABOUT,
  IDC_LIST = 110, IDC_SUMMARY, IDC_TAB, IDC_LV_ATTR, IDC_LV_SELF, IDC_LV_ERR, IDC_LV_DET, IDC_RAW,
  IDC_ST_SHORT = 120, IDC_ST_LONG, IDC_ST_ABORT, IDC_ST_PROGRESS, IDC_ST_LABEL,
  IDM_SAVE_HTML = 201, IDM_SAVE_TEXT, IDM_SAVE_JSON, IDM_SAVE_CSV, IDM_SAVE_IMAGE,
  IDM_DB_UPDATE = 210, IDM_ABOUT,
  IDM_OP_SOUND = 220, IDM_OP_EVENTLOG, IDM_OP_HIDE, IDM_OP_POWER,
  IDM_OP_AUTO_FIRST = 230,       // + index in AUTO_MINUTES
  IDM_OP_THEME_FIRST = 240,      // + Theme
  IDM_LANG_AUTO = 300, IDM_LANG_FIRST = 301,
};

enum {
  WM_APP_PROGRESS = WM_APP + 1, // wParam: generation, lParam: Progress*
  WM_APP_PHASE1,               // wParam: generation, lParam: DriveList* (all drives, without text output)
  WM_APP_TEXT,                 // wParam: generation, lParam: TextResult* (smartctl -x text of one drive)
  WM_APP_READDONE,             // wParam: generation, lParam: 1 = the search for drives failed
  WM_APP_STRESULT,             // lParam: StResult*
  WM_APP_POLL,                 // lParam: PollResult*
  WM_APP_REREAD,               // lParam: Drive* (re-read drive)
  WM_APP_POWERDONE,            // to the APM/AAM dialog. lParam: PowerResult*
  WM_APP_DBDONE,               // wParam: DbUpdate, lParam: std::wstring* (detail)
};

const UINT_PTR TIMER_POLL = 1;
const UINT_PTR TIMER_ANIM = 2;
const UINT_PTR TIMER_AUTO = 3;
const int AUTO_MINUTES[] = { 0, 1, 5, 10, 30, 60 };   // 0 = off
const int MAX_PARALLEL = 3;     // smartctl processes running at the same time

// Colors
static COLORREF C_BG, C_PANEL, C_HEADER, C_HEADER_HI, C_HEADER_PR, C_TEXT, C_TEXT2, C_BORDER, C_ACCENT, C_TILE, C_INFO,
                C_STATUS, C_TRACK, C_RING;
static bool g_dark = false;

static void set_palette(bool dark)
{
  g_dark = dark;
  C_BG        = dark ? RGB(0x0F, 0x17, 0x2A) : RGB(0xF1, 0xF5, 0xF9);
  C_PANEL     = dark ? RGB(0x1E, 0x29, 0x3B) : RGB(0xFF, 0xFF, 0xFF);
  C_HEADER    = dark ? RGB(0x0B, 0x11, 0x20) : RGB(0x1E, 0x29, 0x3B);
  C_HEADER_HI = RGB(0x33, 0x41, 0x55);
  C_HEADER_PR = RGB(0x47, 0x55, 0x69);
  C_TEXT      = dark ? RGB(0xE2, 0xE8, 0xF0) : RGB(0x0F, 0x17, 0x2A);
  C_TEXT2     = dark ? RGB(0x94, 0xA3, 0xB8) : RGB(0x64, 0x74, 0x8B);
  C_BORDER    = dark ? RGB(0x3B, 0x4A, 0x60) : RGB(0xE2, 0xE8, 0xF0);
  C_ACCENT    = RGB(0x38, 0xBD, 0xF8);
  C_TILE      = dark ? RGB(0x27, 0x34, 0x49) : RGB(0xF8, 0xFA, 0xFC);
  C_INFO      = dark ? RGB(0x60, 0xA5, 0xFA) : RGB(0x3B, 0x82, 0xF6);
  C_STATUS    = dark ? RGB(0x0B, 0x11, 0x20) : RGB(0xE2, 0xE8, 0xF0);
  C_TRACK     = dark ? RGB(0x47, 0x55, 0x69) : RGB(0xCB, 0xD5, 0xE1);
  C_RING      = dark ? RGB(0x33, 0x41, 0x55) : RGB(0xFF, 0xFF, 0xFF);
}

static COLORREF health_color(Health h)
{
  switch (h) {
    case Health::Good:    return RGB(0x16, 0xA3, 0x4A);
    case Health::Caution: return RGB(0xF5, 0x9E, 0x0B);
    case Health::Bad:     return RGB(0xDC, 0x26, 0x26);
    default:              return RGB(0x6B, 0x72, 0x80);
  }
}

static COLORREF health_tint(Health h)
{
  if (g_dark)
    switch (h) {
      case Health::Good:    return RGB(0x14, 0x3D, 0x2B);
      case Health::Caution: return RGB(0x4A, 0x36, 0x10);
      case Health::Bad:     return RGB(0x50, 0x1E, 0x24);
      default:              return RGB(0x33, 0x41, 0x55);
    }
  switch (h) {
    case Health::Good:    return RGB(0xDC, 0xFC, 0xE7);
    case Health::Caution: return RGB(0xFE, 0xF3, 0xC7);
    case Health::Bad:     return RGB(0xFE, 0xE2, 0xE2);
    default:              return RGB(0xE5, 0xE7, 0xEB);
  }
}

static COLORREF health_text_color(Health h)
{
  if (g_dark)
    switch (h) {
      case Health::Good:    return RGB(0x6E, 0xE7, 0x9F);
      case Health::Caution: return RGB(0xFB, 0xCF, 0x5B);
      case Health::Bad:     return RGB(0xFC, 0xA5, 0xA5);
      default:              return RGB(0xCB, 0xD5, 0xE1);
    }
  switch (h) {
    case Health::Good:    return RGB(0x15, 0x80, 0x3D);
    case Health::Caution: return RGB(0xB4, 0x53, 0x09);
    case Health::Bad:     return RGB(0xB9, 0x1C, 0x1C);
    default:              return RGB(0x4B, 0x55, 0x63);
  }
}

// ---------------------------------------------------------------------------
// Globals

static HINSTANCE g_inst;
static HWND g_hwnd, g_list, g_summary, g_tab, g_lv[4], g_raw;
static HWND g_tip;                 // tooltip of the drive list
static int  g_tip_item = -1;       // list item the tooltip belongs to
const int NUM_BTN = 5;
static HWND g_btn[NUM_BTN];
static HWND g_st_btn[3], g_st_progress, g_st_label;
static bool g_st_bar = true;           // room for the progress bar next to the buttons
static int  g_dpi = 96;
static HFONT g_font, g_font_bold, g_font_small, g_font_title, g_font_big, g_font_tile, g_font_mono, g_font_header;
static HBRUSH g_br_bg, g_br_panel, g_br_tab;
static COLORREF g_tab_color;       // background of the tab pages, depends on the theme of Windows
static ULONG_PTR g_gdiplus_token;

static std::vector<std::unique_ptr<Drive>> g_drives;
static int  g_sel = -1;
static std::atomic<bool> g_busy{ false };
static std::atomic<bool> g_poll_busy{ false };
static int  g_generation = 0;
static std::wstring g_status;
static std::wstring g_smartctl;
static std::wstring g_db_arg;      // "-B drivedb.h " if smartctl would not find the file by itself
static SRWLOCK g_db_arg_lock = SRWLOCK_INIT;   // threads read it, an update of the drive database may change it
static HWND g_last_focus;          // control that had the keyboard when the window became inactive
static std::wstring g_demo_dir;
static int g_demo_select = 0, g_demo_tab = 0;
static int g_demo_dpi = 0;         // --demo-dpi: for screenshots that are scaled down afterwards
static std::wstring g_export_file; // --export: save and exit
static int g_demo_delay = 0;       // --demo-delay: ms per drive (to test the start dialog)
static HWND g_splash;              // start dialog, until the drives have been read
static int  g_prog_done = 0, g_prog_total = 0;  // total 0 = still searching
static int  g_prog_phase = 1;      // 1 = drives, 2 = text output
static std::wstring g_prog_name;
static int  g_anim = 0;            // animation step of the progress bars
static int  g_pending_export = -1; // ExportFormat to save after reading
static std::wstring g_smartctl_version;
static int  g_hot_btn = -1;
static int  g_tab_sel = 0;
// Options
static int  g_auto_min = 0;        // minutes between two automatic refreshes, 0 = off
enum Theme { TH_AUTO, TH_LIGHT, TH_DARK };
static int  g_theme = TH_AUTO;     // appearance, automatic = as set in Windows
static bool g_sound = false;       // when a rating gets worse
static bool g_eventlog = false;    // rating changes go to the event log of Windows
static bool g_cli_hide = false, g_cli_eventlog = false;   // --hide-serials, --eventlog

static int S(int v) { return MulDiv(v, g_dpi, 96); }
static float S(float v) { return v * g_dpi / 96.0f; }

// ---------------------------------------------------------------------------
// Settings (HKCU\Software\fixsomebits\DriveToolbox)

static const wchar_t * REG_KEY = L"Software\\fixsomebits\\DriveToolbox";

static DWORD load_setting_dword(const wchar_t * name, DWORD def, const wchar_t * sub = L"")
{
  DWORD v = 0, sz = sizeof(v);
  return RegGetValueW(HKEY_CURRENT_USER, (std::wstring(REG_KEY) + sub).c_str(), name, RRF_RT_REG_DWORD, nullptr, &v, &sz) == ERROR_SUCCESS ? v : def;
}

static void load_settings()
{
  set_language((int)load_setting_dword(L"Language", (DWORD)-1));
  // Saving from the command line depends on the command line only
  g_hide_serials = g_export_file.empty() ? load_setting_dword(L"HideSerials", 0) != 0 : g_cli_hide;
  g_eventlog     = g_export_file.empty() ? load_setting_dword(L"EventLog", 0) != 0 : g_cli_eventlog;
  if (!g_export_file.empty())
    return;
  g_sound = load_setting_dword(L"Sound", 0) != 0;
  g_theme = (int)std::min<DWORD>(load_setting_dword(L"Theme", TH_AUTO), TH_DARK);
  const int min = (int)load_setting_dword(L"AutoRefresh", 0);
  for (int a : AUTO_MINUTES)
    if (a == min)
      g_auto_min = min;
}

static void save_setting_dword(const wchar_t * name, DWORD v, const wchar_t * sub = L"")
{
  HKEY k;
  if (RegCreateKeyExW(HKEY_CURRENT_USER, (std::wstring(REG_KEY) + sub).c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &k, nullptr) == ERROR_SUCCESS) {
    RegSetValueExW(k, name, 0, REG_DWORD, (const BYTE *)&v, sizeof(v));
    RegCloseKey(k);
  }
}

static void save_placement()
{
  WINDOWPLACEMENT wp = {}; wp.length = sizeof(wp);
  if (!GetWindowPlacement(g_hwnd, &wp))
    return;
  HKEY k;
  if (RegCreateKeyExW(HKEY_CURRENT_USER, REG_KEY, 0, nullptr, 0, KEY_WRITE, nullptr, &k, nullptr) == ERROR_SUCCESS) {
    RegSetValueExW(k, L"WindowPlacement", 0, REG_BINARY, (const BYTE *)&wp, sizeof(wp));
    RegCloseKey(k);
  }
}

static bool load_placement(WINDOWPLACEMENT & wp)
{
  HKEY k;
  bool ok = false;
  if (RegOpenKeyExW(HKEY_CURRENT_USER, REG_KEY, 0, KEY_READ, &k) == ERROR_SUCCESS) {
    DWORD sz = sizeof(wp), type = 0;
    ok = RegQueryValueExW(k, L"WindowPlacement", nullptr, &type, (LPBYTE)&wp, &sz) == ERROR_SUCCESS &&
         type == REG_BINARY && sz == sizeof(wp) && wp.length == sizeof(wp);
    RegCloseKey(k);
  }
  return ok;
}

// ---------------------------------------------------------------------------
// Fonts

static HFONT make_font(int pt10, int weight, const wchar_t * face = L"Segoe UI")
{
  LOGFONTW lf = {};
  lf.lfHeight = -MulDiv(pt10, g_dpi, 720);
  lf.lfWeight = weight;
  lf.lfCharSet = DEFAULT_CHARSET;
  lf.lfQuality = CLEARTYPE_QUALITY;
  wcscpy_s(lf.lfFaceName, face);
  return CreateFontIndirectW(&lf);
}

static void create_fonts()
{
  HFONT * all[] = { &g_font, &g_font_bold, &g_font_small, &g_font_title, &g_font_big, &g_font_tile, &g_font_mono, &g_font_header };
  for (HFONT * f : all)
    if (*f) { DeleteObject(*f); *f = nullptr; }
  g_font        = make_font(95, FW_NORMAL);
  g_font_bold   = make_font(95, FW_SEMIBOLD);
  g_font_small  = make_font(85, FW_NORMAL);
  g_font_title  = make_font(150, FW_SEMIBOLD);
  g_font_big    = make_font(170, FW_BOLD);
  g_font_tile   = make_font(130, FW_SEMIBOLD);
  g_font_mono   = make_font(90, FW_NORMAL, L"Consolas");
  g_font_header = make_font(160, FW_SEMIBOLD);
}

// ---------------------------------------------------------------------------
// Drawing helpers

static Gdiplus::Color gcol(COLORREF c, BYTE a = 255)
{
  return Gdiplus::Color(a, GetRValue(c), GetGValue(c), GetBValue(c));
}

static void fill_round(HDC hdc, const RECT & r, int radius, COLORREF c)
{
  Gdiplus::Graphics g(hdc);
  g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
  Gdiplus::GraphicsPath p;
  float x = (float)r.left, y = (float)r.top, w = (float)(r.right - r.left), h = (float)(r.bottom - r.top);
  float d = (float)min(radius * 2, (int)min(w, h));
  if (d < 1) d = 1;
  p.AddArc(x, y, d, d, 180, 90);
  p.AddArc(x + w - d, y, d, d, 270, 90);
  p.AddArc(x + w - d, y + h - d, d, d, 0, 90);
  p.AddArc(x, y + h - d, d, d, 90, 90);
  p.CloseFigure();
  Gdiplus::SolidBrush b(gcol(c));
  g.FillPath(&b, &p);
}

static void fill_circle(HDC hdc, int x, int y, int d, COLORREF c)
{
  Gdiplus::Graphics g(hdc);
  g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
  Gdiplus::SolidBrush b(gcol(c));
  g.FillEllipse(&b, x, y, d, d);
}

// Ring with percentage arc. The round line caps reach half the pen width
// beyond the arc ends, so the arc is shortened by that amount at both ends;
// otherwise the caps close the gap at e.g. 98 % and the ring looks full.
// Below 100 % a gap of at least one pen width always stays visible.
static void ring(HDC hdc, int x, int y, int d, int width, COLORREF bg, COLORREF fg, int percent)
{
  Gdiplus::Graphics g(hdc);
  g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
  float hw = width / 2.0f;
  float rd = d - width + 0.0f;          // diameter of the pen centre line
  Gdiplus::Pen pb(gcol(bg), (float)width);
  g.DrawEllipse(&pb, x + hw, y + hw, rd, rd);
  if (percent <= 0)
    return;
  Gdiplus::Pen pf(gcol(fg), (float)width);
  if (percent >= 100) {
    g.DrawEllipse(&pf, x + hw, y + hw, rd, rd);
    return;
  }
  const float rad2deg = 57.29578f;
  float r = rd / 2;
  float cap = hw / r * rad2deg;         // angle covered by one round cap
  float min_gap = width / r * rad2deg;  // smallest visible gap
  float visual = std::min(360.0f * percent / 100.0f, 360.0f - min_gap);
  float sweep = visual - 2 * cap;       // arc without the caps
  pf.SetStartCap(Gdiplus::LineCapRound);
  pf.SetEndCap(Gdiplus::LineCapRound);
  if (sweep < 0.5f) {
    // Very small values: only a dot of pen width
    float a = (-90.0f + visual / 2) / rad2deg;
    float cx = x + d / 2.0f + r * cosf(a), cy = y + d / 2.0f + r * sinf(a);
    Gdiplus::SolidBrush b(gcol(fg));
    g.FillEllipse(&b, cx - hw, cy - hw, (float)width, (float)width);
    return;
  }
  g.DrawArc(&pf, x + hw, y + hw, rd, rd, -90.0f + cap, sweep);
}

// Filled width of a rounded bar: below 100 % a gap of at least the bar height
// stays visible, so that e.g. 98 % does not look like 100 %
// Colour of the life bar: wear (below 30 % orange, below 10 % red), but never
// better than the overall rating, so that a drive rated "Caution" or "Bad"
// does not show a green bar
static COLORREF life_bar_color(const Drive & d, int life)
{
  Health h = life < 10 ? Health::Bad : life < 30 ? Health::Caution : Health::Good;
  if (d.health == Health::Bad || (d.health == Health::Caution && h == Health::Good))
    h = d.health;
  return health_color(h);
}

static int bar_fill(int w, int h, int percent)
{
  if (percent >= 100)
    return w;
  return std::max(0, std::min(w * percent / 100, w - h));
}

static void draw_text(HDC hdc, const std::wstring & s, RECT r, HFONT f, COLORREF c, UINT flags)
{
  HGDIOBJ old = SelectObject(hdc, f);
  SetTextColor(hdc, c);
  SetBkMode(hdc, TRANSPARENT);
  DrawTextW(hdc, s.c_str(), (int)s.size(), &r, flags | DT_NOPREFIX);
  SelectObject(hdc, old);
}

static SIZE text_size(HDC hdc, const std::wstring & s, HFONT f)
{
  HGDIOBJ old = SelectObject(hdc, f);
  SIZE sz = {};
  GetTextExtentPoint32W(hdc, s.c_str(), (int)s.size(), &sz);
  SelectObject(hdc, old);
  return sz;
}

static std::wstring health_label(Health h) { return health_text(h); }

// ---------------------------------------------------------------------------
// smartctl access

static std::set<std::string> g_twins;     // second names of drives that are in the list already, see WM_APP_PHASE1
static bool g_automatic = false;          // the drives are read by the automatic refresh
static int  g_read_lang = -1;             // language when the drives were read

static std::string strip_to_json(const std::string & s)
{
  size_t p = s.find('{');
  return p == std::string::npos ? std::string() : s.substr(p);
}

static std::wstring dev_args(const Drive & d)
{
  std::wstring a;
  if (!d.dev_type.empty())
    a += L"-d " + quote_arg(utf8_to_w(d.dev_type)) + L" ";
  a += quote_arg(utf8_to_w(d.dev_name));
  return a;
}

// All calls of smartctl. The working directory is its own folder
static bool run_smartctl(const std::wstring & args, std::string & out, unsigned & code)
{
  AcquireSRWLockShared(&g_db_arg_lock);
  const std::wstring db = g_db_arg;
  ReleaseSRWLockShared(&g_db_arg_lock);
  return run_process(g_smartctl, db + args, out, code, 120000, g_smartctl.substr(0, g_smartctl.find_last_of(L'\\')));
}

// smartctl looks for drivedb.h with the ANSI functions of Windows and does not find it in a folder
// with other characters, so it needs help there
static void find_db_arg()
{
  const std::wstring db = drivedb_file(g_smartctl);
  BOOL lost = FALSE;
  // The code page of the system: DriveToolbox itself has UTF-8 in its manifest, smartctl does not
  DWORD cp = 0;
  GetLocaleInfoW(LOCALE_SYSTEM_DEFAULT, LOCALE_IDEFAULTANSICODEPAGE | LOCALE_RETURN_NUMBER, (LPWSTR)&cp, sizeof(cp) / sizeof(WCHAR));
  if (cp && cp != CP_UTF8)
    WideCharToMultiByte(cp, WC_NO_BEST_FIT_CHARS, db.c_str(), -1, nullptr, 0, nullptr, &lost);
  const wchar_t * arg = lost && GetFileAttributesW(db.c_str()) != INVALID_FILE_ATTRIBUTES ? L"-B drivedb.h " : L"";
  AcquireSRWLockExclusive(&g_db_arg_lock);
  g_db_arg = arg;
  ReleaseSRWLockExclusive(&g_db_arg_lock);
}

// Number of the disk in Windows for a name of smartctl (/dev/sda, /dev/pd0), -1 if it has none
static int disk_number(const std::string & dev)
{
  if (!dev.compare(0, 7, "/dev/sd") && dev.size() >= 8 && dev.size() <= 9) {
    int n = 0;
    for (size_t i = 7; i < dev.size(); i++) {
      if (dev[i] < 'a' || dev[i] > 'z')
        return -1;
      n = n * 26 + (dev[i] - 'a' + 1);
    }
    return n - 1;
  }
  if (!dev.compare(0, 7, "/dev/pd") && dev.size() >= 8 && dev.size() <= 10 && dev.find_first_not_of("0123456789", 7) == std::string::npos)
    return atoi(dev.c_str() + 7);
  return -1;
}

// Letters of all volumes that have a part on this disk
static std::wstring drive_letters(int disk)
{
  std::wstring r;
  const DWORD used = GetLogicalDrives();
  for (int i = 0; i < 26 && disk >= 0; i++) {
    const wchar_t c = (wchar_t)(L'A' + i);
    if (!(used & (1u << i)))
      continue;
    const UINT type = GetDriveTypeW((std::wstring(1, c) + L":\\").c_str());
    if (type != DRIVE_FIXED && type != DRIVE_REMOVABLE)      // do not wake up network drives
      continue;
    HANDLE h = CreateFileW((std::wstring(L"\\\\.\\") + c + L":").c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE)
      continue;
    alignas(VOLUME_DISK_EXTENTS) BYTE buf[sizeof(VOLUME_DISK_EXTENTS) + 63 * sizeof(DISK_EXTENT)] = {};
    DWORD got = 0;
    if (DeviceIoControl(h, IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS, nullptr, 0, buf, sizeof(buf), &got, nullptr)) {
      const auto * e = (const VOLUME_DISK_EXTENTS *)buf;
      for (DWORD n = 0; n < e->NumberOfDiskExtents && n < 64; n++)
        if ((int)e->Extents[n].DiskNumber == disk) {
          r += (r.empty() ? L"" : L", ") + std::wstring(1, c) + L":";
          break;
        }
    }
    CloseHandle(h);
  }
  return r;
}

// How the drive is connected (STORAGE_BUS_TYPE), -1 if unknown
static int query_bus(int n)
{
  if (n < 0)
    return -1;
  HANDLE h = CreateFileW((L"\\\\.\\PhysicalDrive" + std::to_wstring(n)).c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
  if (h == INVALID_HANDLE_VALUE)
    return -1;
  STORAGE_PROPERTY_QUERY q = {};
  q.PropertyId = StorageDeviceProperty;
  q.QueryType = PropertyStandardQuery;
  alignas(STORAGE_DEVICE_DESCRIPTOR) BYTE buf[4096] = {};
  DWORD got = 0;
  BOOL ok = DeviceIoControl(h, IOCTL_STORAGE_QUERY_PROPERTY, &q, sizeof(q), buf, sizeof(buf), &got, nullptr);
  CloseHandle(h);
  return ok && got >= offsetof(STORAGE_DEVICE_DESCRIPTOR, BusType) + sizeof(STORAGE_BUS_TYPE) ? (int)((STORAGE_DEVICE_DESCRIPTOR *)buf)->BusType : -1;
}

static void read_drive_json(Drive & d, bool wake = true);

// A drive that the scan takes for NVMe, asked as SATA. false: it is none, and d is unchanged
static std::mutex g_sata_mutex;
static std::set<std::string> g_sata_ids;        // these have answered as SATA before
static bool read_as_sata(Drive & d, bool wake)
{
  Drive sata = d;
  sata.dev_type = "sat";
  sata.protocol.clear();
  read_drive_json(sata, wake);
  // Some adapters answer for an NVMe drive themselves, but without capacity or S.M.A.R.T.
  const bool ok = sata.asleep || (sata.read_ok && sata.capacity_bytes && jbool(sata.j, { "smart_support", "available" }));
  std::lock_guard<std::mutex> g(g_sata_mutex);
  if (ok) {
    g_sata_ids.insert(d.id);
    d = std::move(sata);
  }
  else
    g_sata_ids.erase(d.id);
  return ok;
}

// wake = false: a hard disk in standby is not read, d.asleep is set instead
static void read_drive_json(Drive & d, bool wake)
{
  const bool snt = d.dev_type.compare(0, 3, "snt") == 0;
  if (snt && !wake) {
    // Automatic refresh: the question for NVMe might wake up a hard disk
    bool known;
    { std::lock_guard<std::mutex> g(g_sata_mutex); known = g_sata_ids.count(d.id) > 0; }
    if (known && read_as_sata(d, wake))
      return;
  }
  std::string out;
  unsigned code = 0;
  const unsigned ASLEEP = 255;                  // smartctl itself never ends with all bits set
  bool ran = run_smartctl((wake ? L"-x -j " : L"-n standby," + std::to_wstring(ASLEEP) + L" -x -j ") + dev_args(d), out, code);
  if (ran && !wake && code == ASLEEP) {
    json j;
    try { j = json::parse(strip_to_json(out)); } catch (...) {}
    // -1: the question failed. smartctl takes that for a sleeping drive, but some USB adapters just do not know it
    const json * p = jget(j, { "power_mode" });
    if (p && p->is_array() && !p->empty())
      p = &p->back();
    if (!p || jint(*p, { "ata_value" }, 0) != -1) {
      d.asleep = true;
      return;
    }
    ran = run_smartctl(L"-x -j " + dev_args(d), out, code);
  }
  // Adapters like the Realtek RTL9210B take NVMe and SATA drives, but the drive database only knows them for NVMe.
  // NVMe has been asked already (that can take a minute), so it is not asked again with "snt*/sat"
  if (snt && ran && ((code & 0x02) || out.find("\"model_name\"") == std::string::npos) && read_as_sata(d, wake))
    return;
  if (ran) {
    try {
      d.j = json::parse(strip_to_json(out));
    }
    catch (...) {
      d.j = json::object();
    }
    d.exit_status = (int)code;
  }
  d.disk_no = disk_number(d.dev_name);
  d.bus = query_bus(d.disk_no);
  d.letters = drive_letters(d.disk_no);
  analyze_drive(d);
  // An empty slot of a card reader and a dead drive look alike here, only the text output tells
  if (d.protocol == "SCSI" && !d.capacity_bytes && run_smartctl(L"-i " + dev_args(d), out, code))
    d.no_medium = out.find("NO MEDIUM") != std::string::npos;
}

static std::string read_drive_text(const Drive & d)
{
  std::string txt;
  unsigned code = 0;
  run_smartctl(L"-x " + dev_args(d), txt, code);
  return txt;
}

static void read_drive(Drive & d)
{
  read_drive_json(d);
  d.text = read_drive_text(d);
}

static bool is_card_reader_slot(const Drive & d)
{
  // Empty card reader slots and similar: SCSI devices without medium. A drive that cannot be
  // read is not one of them and must stay visible
  return d.protocol == "SCSI" && !d.behind_raid() && !d.capacity_bytes && (d.no_medium || d.read_ok);
}

typedef std::vector<std::unique_ptr<Drive>> DriveList;
struct Progress { int done, total, phase; std::wstring name; };
struct TextResult { std::string id, text; };

static void post_progress(HWND hwnd, int gen, int done, int total, int phase, const std::wstring & name)
{
  PostMessageW(hwnd, WM_APP_PROGRESS, gen, (LPARAM)new Progress{ done, total, phase, name });
}

// Run job(i) for i = 0..n-1 in up to MAX_PARALLEL threads
template <class F>
static void parallel_for(int n, F job)
{
  std::atomic<int> next{ 0 };
  int nt = std::min(MAX_PARALLEL, n);
  std::vector<std::thread> th;
  for (int t = 0; t < nt; t++)
    th.emplace_back([&] {
      for (int i; (i = next++) < n; )
        try { job(i); } catch (...) {}          // one strange drive must not take the others with it
    });
  for (auto & t : th)
    t.join();
}

static std::string read_file(const std::wstring & path)
{
  std::ifstream in(path.c_str(), std::ios::binary);
  std::stringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

// Reads all drives in two phases:
// 1. smartctl -x -j of every drive (everything the user interface needs)
// 2. smartctl -x text output (raw output tab, text export) in the background
// skip: second names of drives that are in the list already (automatic refresh)
// dozing: drives that are left alone if they are in standby (automatic refresh)
static void worker_refresh(HWND hwnd, int gen, const std::set<std::string> & dozing,
                           const std::set<std::string> & skip)
{
  std::vector<Drive> list;
  std::vector<std::wstring> demo_files;
  bool failed = false;
  post_progress(hwnd, gen, 0, 0, 1, L"");

  if (!g_demo_dir.empty()) {
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((g_demo_dir + L"\\*.json").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
      do demo_files.push_back(fd.cFileName); while (FindNextFileW(h, &fd));
      FindClose(h);
    }
    std::sort(demo_files.begin(), demo_files.end());
    list.resize(demo_files.size());
  }
  else {
    std::string out;
    unsigned code = 0;
    json scan;
    if (run_smartctl(L"--scan-open -j", out, code)) {
      try { scan = json::parse(strip_to_json(out)); } catch (...) {}
    }
    failed = !scan.is_object();
    if (const json * devs = jget(scan, { "devices" })) {
      if (devs->is_array()) {
        for (const auto & e : *devs) {
          Drive d;
          d.dev_name = jstr(e, { "name" });
          d.dev_type = jstr(e, { "type" });
          d.protocol = jstr(e, { "protocol" });
          // smartctl calls a SATA drive "sat+megaraid,8", but only "megaraid,8" if it does not answer
          d.id = d.dev_name + " " + (d.dev_type.compare(0, 13, "sat+megaraid,") ? d.dev_type : d.dev_type.substr(4));
          if (!d.dev_name.empty())
            list.push_back(d);
        }
      }
    }
  }

  // Other drives or names than last time: a second name may have become the only one, so all are read
  static std::set<std::string> last_ids;          // there is only one refresh at a time
  std::set<std::string> ids;
  for (const auto & d : list)
    ids.insert(d.id);
  const bool same_ids = ids == last_ids;
  last_ids = std::move(ids);

  // Phase 1
  const int n = (int)list.size();
  auto result = new DriveList(n);
  std::atomic<int> done{ 0 };
  post_progress(hwnd, gen, 0, n, 1, L"");
  parallel_for(n, [&](int i) {
    if (same_ids && skip.count(list[i].id)) {
      post_progress(hwnd, gen, ++done, n, 1, L"");
      return;
    }
    auto d = std::make_unique<Drive>(list[i]);
    if (!g_demo_dir.empty()) {
      if (g_demo_delay > 0)
        Sleep(g_demo_delay);
      const std::wstring & f = demo_files[i];
      try { d->j = json::parse(strip_to_json(read_file(g_demo_dir + L"\\" + f))); } catch (...) { d->j = json::object(); }
      d->text = read_file(g_demo_dir + L"\\" + f.substr(0, f.size() - 5) + L".txt");
      d->dev_name = jstr(d->j, { "device", "name" });
      d->dev_type = jstr(d->j, { "device", "type" });
      d->protocol = jstr(d->j, { "device", "protocol" });
      d->id = d->dev_name + " " + d->dev_type;
      d->disk_no = disk_number(d->dev_name);
      d->letters = utf8_to_w(jstr(d->j, { "demo_letters" }));
      analyze_drive(*d);
    }
    else
      read_drive_json(*d, !dozing.count(d->id));
    std::wstring name = d->model;
    (*result)[i] = std::move(d);
    post_progress(hwnd, gen, ++done, n, 1, name);
  });

  // Drives for phase 2 (copy of the identification, the drives belong to the window now)
  std::vector<Drive> idents;
  // (in demo mode only with --demo-delay, to test the progress display)
  if (g_demo_dir.empty() || g_demo_delay > 0)
    for (const auto & d : *result)
      if (d && d->read_ok && !d->asleep)
        idents.push_back(Drive(*d));
  PostMessageW(hwnd, WM_APP_PHASE1, gen, (LPARAM)result);

  // Phase 2
  const int m = (int)idents.size();
  std::atomic<int> done2{ 0 };
  if (m)
    post_progress(hwnd, gen, 0, m, 2, L"");
  parallel_for(m, [&](int i) {
    std::string text;
    if (g_demo_dir.empty())
      text = read_drive_text(idents[i]);
    else {
      Sleep(g_demo_delay);
      text = idents[i].text;
    }
    auto r = new TextResult{ idents[i].id, text };
    PostMessageW(hwnd, WM_APP_TEXT, gen, (LPARAM)r);
    post_progress(hwnd, gen, ++done2, m, 2, L"");
  });
  PostMessageW(hwnd, WM_APP_READDONE, gen, failed);
}

// ---------------------------------------------------------------------------
// Self-tests

struct StResult { std::string dev; std::wstring msg; bool ok; bool abort; SelfTestSnap before; };
struct PollResult { std::string dev; int id; SelfTestSnap now; };

// Polling takes longer once the drive has reported the test
static void set_poll_timer()
{
  UINT ms = 0;
  for (auto & d : g_drives)
    if (d->selftest.running && ms != 2000)
      ms = d->selftest.seen ? 5000 : 2000;
  if (ms)
    SetTimer(g_hwnd, TIMER_POLL, ms, nullptr);
  else
    KillTimer(g_hwnd, TIMER_POLL);
}

static std::wstring selftest_text(const SelfTestState & st)
{
  switch (st.text) {
    case StText::Starting: return tr(S_ST_STARTING);
    case StText::Started:  return tr(S_ST_STARTED);
    case StText::Aborted:  return tr(S_ST_ABORTED);
    case StText::Done:     return fmt(tr(S_ST_DONE), utf8_to_w(st.result));
    case StText::NotRun:   return tr(S_ST_NOT_RUN);
    case StText::NoResult: return tr(S_ST_NO_RESULT);
    case StText::NoAnswer: return tr(S_ST_NO_ANSWER);
    default:               return L"";
  }
}

static bool selftest_question(const std::wstring & dev, SelfTestSnap & s)
{
  std::string out;
  unsigned code = 0;
  if (!run_smartctl(L"-c -l selftest -j " + dev, out, code))
    return false;
  try { s = selftest_snap(json::parse(strip_to_json(out))); } catch (...) {}
  return s.ok;
}

static Drive * find_drive(const std::string & id)
{
  for (auto & d : g_drives)
    if (d->id == id)
      return d.get();
  return nullptr;
}

static void update_selftest_controls();

static void start_selftest(int kind) // 0 short, 1 long, 2 abort
{
  if (g_sel < 0 || g_sel >= (int)g_drives.size())
    return;
  if (!g_demo_dir.empty() || g_busy) {
    MessageBoxW(g_hwnd, tr(g_busy ? S_BUSY : S_DEMO_NO_ACTION), APP_NAME_W, MB_ICONINFORMATION);
    return;
  }
  // A copy: while a message box is open, the drives may be read again and the original is gone
  const Drive d = *g_drives[g_sel];
  if (d.behind_raid()) {
    MessageBoxW(g_hwnd, tr(S_ST_RAID), APP_NAME_W, MB_ICONINFORMATION);
    return;
  }
  if (kind == 2) {
    if (!d.selftest.running) {
      MessageBoxW(g_hwnd, tr(S_ST_NO_RUNNING), APP_NAME_W, MB_ICONINFORMATION);
      return;
    }
  }
  else {
    if (!d.selftest_supported) {
      MessageBoxW(g_hwnd, tr(S_ST_NOT_SUPPORTED), APP_NAME_W, MB_ICONINFORMATION);
      return;
    }
    int minutes = (kind == 0) ? d.selftest_short_min : d.selftest_long_min;
    std::wstring tm = minutes > 0 ? fmt(tr(S_ST_CONFIRM_TIME), fmt_int(minutes)) : L"";
    std::wstring q = std::wstring(tr(kind == 0 ? S_ST_ASK_SHORT : S_ST_ASK_LONG)) + L"\n\n" + d.model + L" – " + d.name_letters() + L"\n" +
                     tm + (tm.empty() ? L"\n" : L"\n\n") + tr(S_ST_CONFIRM);
    if (d.selftest_no_log)
      q += std::wstring(L"\n\n") + tr(S_ST_NO_LOG_ASK);
    if (MessageBoxW(g_hwnd, q.c_str(), APP_NAME_W, MB_ICONQUESTION | MB_OKCANCEL) != IDOK)
      return;
  }
  if (g_busy)                                  // a refresh may have begun while the question was open
    return;
  std::string dev = d.id;
  if (Drive * now = kind == 2 ? nullptr : find_drive(dev)) {
    now->selftest.starting = true;             // a sleeping hard disk needs some seconds to answer
    now->selftest.text = StText::Starting;
    update_selftest_controls();
  }
  const std::wstring where = dev_args(d);
  std::wstring args = (kind == 0 ? L"-t short " : kind == 1 ? L"-t long " : L"-X ") + dev_args(d);
  HWND hwnd = g_hwnd;
  std::wstring exe = g_smartctl;
  std::thread([=] {
    std::string out;
    unsigned code = 0;
    auto r = new StResult{ dev, L"", false, kind == 2, {} };
    if (kind != 2)
      selftest_question(where, r->before);     // to see later if the drive has really done something
    bool ran = run_smartctl(args, out, code);
    r->ok = ran && !(code & 0x03) &&
            (kind == 2 ? (out.find("abort") != std::string::npos || out.find("Abort") != std::string::npos)
                       : (out.find("has begun") != std::string::npos));
    if (!r->ok) {
      // Last non-empty lines as message
      std::string msg = out;
      size_t p = msg.find("=== START");
      if (p != std::string::npos)
        msg = msg.substr(p);
      if (msg.size() > 1500)
        msg = msg.substr(msg.size() - 1500);
      r->msg = ran ? utf8_to_w(msg) : exe;
    }
    PostMessageW(hwnd, WM_APP_STRESULT, 0, (LPARAM)r);
  }).detach();
}

static void poll_selftests()
{
  if (g_poll_busy || !g_demo_dir.empty())
    return;
  struct Question { std::string dev; int id; std::wstring args; };
  std::vector<Question> todo;
  for (auto & d : g_drives)
    if (d->selftest.running)
      todo.push_back({ d->id, d->selftest.id, dev_args(*d) });
  if (todo.empty()) {
    KillTimer(g_hwnd, TIMER_POLL);
    return;
  }
  g_poll_busy = true;
  HWND hwnd = g_hwnd;
  std::thread([=] {
    for (const auto & t : todo) {
      auto r = new PollResult{ t.dev, t.id, {} };
      selftest_question(t.args, r->now);
      PostMessageW(hwnd, WM_APP_POLL, 0, (LPARAM)r);
    }
    g_poll_busy = false;
  }).detach();
}

static void reread_drive_async(const Drive & src)
{
  auto copy = new Drive();
  copy->id = src.id;
  copy->dev_name = src.dev_name;
  copy->dev_type = src.dev_type;
  copy->protocol = src.protocol;
  HWND hwnd = g_hwnd;
  std::thread([=] {
    try { read_drive(*copy); } catch (...) {}
    PostMessageW(hwnd, WM_APP_REREAD, 0, (LPARAM)copy);
  }).detach();
}

// ---------------------------------------------------------------------------
// List views

static void lv_set_columns(HWND lv, const std::vector<std::pair<std::wstring, int>> & cols)
{
  // Only if something is different: the user may have changed the width
  static std::map<HWND, std::wstring> current;
  std::wstring key = std::to_wstring(g_dpi);
  for (const auto & c : cols)
    key += L"|" + c.first;
  if (current[lv] == key)
    return;
  current[lv] = key;
  while (ListView_DeleteColumn(lv, 0)) {}
  int i = 0;
  for (const auto & c : cols) {
    LVCOLUMNW col = {};
    col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT;
    col.fmt = c.second < 0 ? LVCFMT_RIGHT : LVCFMT_LEFT;
    col.cx = S(abs(c.second));
    col.pszText = (LPWSTR)c.first.c_str();
    ListView_InsertColumn(lv, i++, &col);
  }
}

static void lv_add(HWND lv, const std::vector<std::wstring> & cells, int flag = 0)
{
  LVITEMW it = {};
  it.mask = LVIF_TEXT | LVIF_PARAM;
  it.iItem = ListView_GetItemCount(lv);
  it.pszText = (LPWSTR)cells[0].c_str();
  it.lParam = flag;
  int idx = ListView_InsertItem(lv, &it);
  for (size_t c = 1; c < cells.size(); c++)
    ListView_SetItemText(lv, idx, (int)c, (LPWSTR)cells[c].c_str());
}

// Keeps position and marked row of a table while it is filled again with the same drive
struct KeepView {
  HWND lv; int top, sel;
  KeepView(HWND h, bool keep) : lv(h), top(keep ? ListView_GetTopIndex(h) : -1), sel(keep ? ListView_GetNextItem(h, -1, LVNI_SELECTED) : -1) {}
  ~KeepView()
  {
    const int n = ListView_GetItemCount(lv);
    if (sel >= 0 && sel < n)
      ListView_SetItemState(lv, sel, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    if (top >= 0 && top < n) {
      ListView_EnsureVisible(lv, n - 1, FALSE);
      ListView_EnsureVisible(lv, top, FALSE);
    }
  }
};

static std::wstring w(const std::string & s) { return utf8_to_w(s); }
static std::wstring num(int64_t v) { return v >= 0 ? fmt_int(v) : tr(S_NA); }

static void fill_attributes(const Drive & d)
{
  HWND lv = g_lv[0];
  SendMessageW(lv, WM_SETREDRAW, FALSE, 0);
  ListView_DeleteAllItems(lv);
  lv_set_columns(lv, { { tr(S_C_ID), -50 }, { tr(S_C_ATTR), 240 }, { tr(S_C_VALUE), -100 }, { tr(S_C_WORST), -95 },
                       { tr(S_C_THRESH), -90 }, { tr(S_C_RAW), 130 }, { tr(S_C_STATUS), 110 } });
  std::vector<AttrRow> rows = attr_rows(d);
  for (const auto & r : rows)
    lv_add(lv, { r.id, r.name, r.value, r.worst, r.thresh, r.raw, r.status },
           r.level == Health::Bad ? 2 : r.level == Health::Caution ? 1 : 0);
  if (rows.empty())
    for (const auto & f : d.findings)
      lv_add(lv, { L"", tr(S_FINDINGS), L"", L"", L"", L"", f.text });
  SendMessageW(lv, WM_SETREDRAW, TRUE, 0);
}

static void fill_selftests(const Drive & d)
{
  HWND lv = g_lv[1];
  SendMessageW(lv, WM_SETREDRAW, FALSE, 0);
  ListView_DeleteAllItems(lv);
  lv_set_columns(lv, { { tr(S_C_NUM), -45 }, { tr(S_C_TYPE), 170 }, { tr(S_C_STATUS), 300 }, { tr(S_C_REMAIN), -70 },
                       { tr(S_C_HOURS), -120 }, { tr(S_C_LBA), 160 } });
  const json & j = d.j;
  const json * t = jget(j, { "ata_smart_self_test_log", "extended", "table" });
  if (!t) t = jget(j, { "ata_smart_self_test_log", "standard", "table" });
  bool nvme = false;
  if (!t) { t = jget(j, { "nvme_self_test_log", "table" }); nvme = true; }
  int n = 0;
  if (t && t->is_array()) {
    // The drive reports the newest first. Oldest first here: a test keeps its number until the log is full
    for (auto it = t->rbegin(); it != t->rend(); ++it) {
      const json & e = *it;
      n++;
      std::wstring type, status, remain, hours, lba;
      int flag = 0;
      if (nvme) {
        type = w(jstr(e, { "self_test_code", "string" }));
        status = w(jstr(e, { "self_test_result", "string" }));
        int64_t r = jint(e, { "self_test_result", "value" }, 0);
        flag = (r >= 5 && r <= 7) ? 2 : 0;
        hours = num(jint(e, { "power_on_hours" }));
        int64_t l = jint(e, { "lba" }, -1);
        lba = l >= 0 ? std::to_wstring(l) : L"-";
        remain = L"-";
      }
      else {
        type = w(jstr(e, { "type", "string" }));
        status = w(jstr(e, { "status", "string" }));
        int64_t v = jint(e, { "status", "value" }, 0);
        flag = ((v >> 4) >= 3 && (v >> 4) <= 8) ? 2 : 0;
        int64_t rem = jint(e, { "status", "remaining_percent" }, -1);
        remain = rem >= 0 ? fmt_int(rem) + L" %" : L"-";
        hours = num(jint(e, { "lifetime_hours" }));
        int64_t l = jint(e, { "lba" }, -1);
        lba = l >= 0 ? std::to_wstring(l) : L"-";
      }
      lv_add(lv, { std::to_wstring(n), type, status, remain, hours, lba }, flag);
    }
  }
  if (!n)
    lv_add(lv, { L"", L"", tr(d.selftest_no_log ? S_ST_NO_LOG : S_ST_NONE_LOGGED), L"", L"", L"" });
  SendMessageW(lv, WM_SETREDRAW, TRUE, 0);
  if (n)
    ListView_EnsureVisible(lv, n - 1, FALSE);
}

static void fill_errlog(const Drive & d)
{
  HWND lv = g_lv[2];
  SendMessageW(lv, WM_SETREDRAW, FALSE, 0);
  ListView_DeleteAllItems(lv);
  const json & j = d.j;
  int n = 0;
  if (const json * t = jget(j, { "nvme_error_information_log", "table" })) {
    lv_set_columns(lv, { { tr(S_C_NUM), -45 }, { tr(S_C_COUNT), -90 }, { tr(S_C_STATUS), 100 }, { L"LBA", -120 },
                         { tr(S_C_DESC), 360 } });
    if (t->is_array()) {
      for (const auto & e : *t) {
        wchar_t sb[16];
        swprintf(sb, 16, L"0x%04X", (unsigned)jint(e, { "status_field", "value" }, 0));
        int64_t l = jint(e, { "lba", "value" }, jint(e, { "lba" }, -1));
        lv_add(lv, { std::to_wstring(++n), num(jint(e, { "error_count" })), sb, l >= 0 ? std::to_wstring(l) : L"-",
                     w(jstr(e, { "status_field", "string" })) });
      }
    }
  }
  else {
    lv_set_columns(lv, { { tr(S_C_NUM), -45 }, { tr(S_C_COUNT), -90 }, { tr(S_C_HOURS), -120 }, { tr(S_C_DESC), 420 } });
    const json * et = jget(j, { "ata_smart_error_log", "extended", "table" });
    if (!et) et = jget(j, { "ata_smart_error_log", "summary", "table" });
    if (et && et->is_array()) {
      for (const auto & e : *et) {
        lv_add(lv, { std::to_wstring(++n), num(jint(e, { "error_number" })), num(jint(e, { "lifetime_hours" })),
                     w(jstr(e, { "error_description" })) });
      }
    }
  }
  if (!n) {
    if (jget(j, { "nvme_error_information_log", "table" }))
      lv_add(lv, { L"", L"", L"", L"", tr(S_ERRLOG_EMPTY) });
    else
      lv_add(lv, { L"", L"", L"", tr(S_ERRLOG_EMPTY) });
  }
  SendMessageW(lv, WM_SETREDRAW, TRUE, 0);
}

// Level of APM (1..254) or AAM (128..254) with a short explanation. -1 = switched off
static std::wstring power_level_text(bool apm, int level)
{
  if (level < 0)
    return tr(S_PM_OFF);
  std::wstring s = std::to_wstring(level);
  if (apm)
    s += std::wstring(L" – ") + tr(level < 128 ? S_PM_STANDBY : S_PM_NOSTANDBY);
  else if (level == 128 || level == 254)
    s += std::wstring(L" – ") + tr(level == 128 ? S_PM_QUIET : S_PM_FAST);
  return s;
}

static int power_level(const json & j, const char * key)
{
  return jbool(j, { key, "enabled" }) ? (int)jint(j, { key, "level" }) : -1;
}

static std::wstring power_text(const json & j, const char * key)
{
  return power_level_text(!strcmp(key, "ata_apm"), power_level(j, key));
}

static bool has_power_settings(const Drive & d)
{
  return d.is_ata() && d.read_ok && !d.behind_raid() && (jget(d.j, { "ata_apm" }) || jget(d.j, { "ata_aam" }));
}

static void fill_details(const Drive & d)
{
  HWND lv = g_lv[3];
  SendMessageW(lv, WM_SETREDRAW, FALSE, 0);
  ListView_DeleteAllItems(lv);
  lv_set_columns(lv, { { tr(S_C_PROPERTY), 280 }, { tr(S_C_VALUE), 520 } });
  const json & j = d.j;
  auto add = [&](const std::wstring & k, const std::wstring & v) { if (!v.empty()) lv_add(lv, { k, v }); };
  auto yn = [](bool b) { return std::wstring(b ? tr(S_YES) : tr(S_NO)); };

  add(tr(S_MODEL), d.model);
  add(tr(S_FAMILY), d.family);
  add(tr(S_SERIAL), shown_serial(d));
  add(tr(S_FIRMWARE), d.firmware);
  if (d.capacity_bytes)
    add(tr(S_CAPACITY), fmt_capacity(d.capacity_bytes) + L" (" + fmt_int((int64_t)d.capacity_bytes) + L" Bytes)");
  add(tr(S_INTERFACE), d.interface_str);
  add(tr(S_DEVICE), d.name_letters());
  add(tr(S_SMARTCTL_NAME), d.smartctl_name());
  int64_t lbs = jint(j, { "logical_block_size" }), pbs = jint(j, { "physical_block_size" });
  if (lbs > 0)
    add(pbs > 0 ? tr(S_D_SECTOR) : tr(S_D_LBA_SIZE), fmt_int(lbs) + (pbs > 0 ? L" / " + fmt_int(pbs) : L"") + L" Bytes");
  if (d.is_ata() && d.rotation_rate >= 0)
    add(tr(S_D_ROTATION), d.rotation_rate == 0 ? tr(S_SSD_NOROT) : fmt_int(d.rotation_rate) + L" rpm");
  add(tr(S_D_FORMFACTOR), w(jstr(j, { "form_factor", "name" })));
  add(tr(S_D_STANDARD), w(jstr(j, { "ata_version", "string" })));
  if (jget(j, { "trim", "supported" }))
    add(tr(S_D_TRIM), yn(jbool(j, { "trim", "supported" })));
  if (jget(j, { "write_cache", "enabled" }))
    add(tr(S_D_WCACHE), yn(jbool(j, { "write_cache", "enabled" })));
  if (jget(j, { "ata_apm" }))
    add(tr(S_APM), power_text(j, "ata_apm"));
  if (jget(j, { "ata_aam" }))
    add(tr(S_AAM), power_text(j, "ata_aam"));
  add(tr(S_D_SECURITY), w(jstr(j, { "ata_security", "string" })));
  if (jget(j, { "smart_support" }))
    add(tr(S_D_SMART_EN), yn(jbool(j, { "smart_support", "available" })) + L" / " + yn(jbool(j, { "smart_support", "enabled" })));
  if (int64_t vid = jint(j, { "nvme_pci_vendor", "id" }); vid >= 0) {
    wchar_t b[32];
    swprintf(b, 32, L"0x%04X / 0x%04X", (unsigned)vid, (unsigned)jint(j, { "nvme_pci_vendor", "subsystem_id" }, 0));
    add(tr(S_D_PCIVENDOR), b);
  }
  if (int64_t ns = jint(j, { "nvme_number_of_namespaces" }); ns >= 0)
    add(tr(S_D_NAMESPACES), fmt_int(ns));
  if (int64_t sl = jint(j, { "nvme_firmware_update_capabilities", "slots" }); sl >= 0)
    add(tr(S_D_FWSLOTS), fmt_int(sl));
  if (d.temp_warn > 0 || d.temp_crit > 0)
    add(tr(S_D_TEMP_THRESH), (d.temp_warn > 0 ? fmt_int(d.temp_warn) + L" °C" : tr(S_NA)) + L" / " +
                             (d.temp_crit > 0 ? fmt_int(d.temp_crit) + L" °C" : tr(S_NA)));
  // Optional admin commands (NVMe): list the true flags
  if (const json * oc = jget(j, { "nvme_optional_admin_commands" })) {
    std::wstring s;
    for (auto it = oc->begin(); it != oc->end(); ++it)
      if (it->is_boolean() && it->get<bool>())
        s += (s.empty() ? L"" : L", ") + w(it.key());
    add(tr(S_D_OPT_CMDS), s);
  }
  // Secure erase capabilities (smartctl with Format NVM Attributes / SANICAP)
  if (const json * f = jget(j, { "nvme_format_nvm_attributes" })) {
    std::wstring s;
    if (jbool(*f, { "crypto_erase_supported" })) s += L"Crypto Erase";
    if (jbool(*f, { "secure_erase_applies_to_all_namespaces" })) s += (s.empty() ? L"" : L", ") + std::wstring(L"all namespaces");
    add(tr(S_D_FORMAT_CAPS), s.empty() ? L"User Data Erase" : s);
  }
  if (const json * sc = jget(j, { "nvme_sanitize_capabilities" })) {
    std::wstring s;
    if (jbool(*sc, { "crypto_erase" })) s += L"Crypto Erase";
    if (jbool(*sc, { "block_erase" })) s += (s.empty() ? L"" : L", ") + std::wstring(L"Block Erase");
    if (jbool(*sc, { "overwrite" })) s += (s.empty() ? L"" : L", ") + std::wstring(L"Overwrite");
    add(tr(S_D_SANITIZE_CAPS), s.empty() ? tr(S_NO) : s);
  }
  // smartctl version
  std::string vi = jstr(j, { "smartctl", "version_info" });
  if (vi.empty()) {
    const json * v = jget(j, { "smartctl", "version" });
    if (v && v->is_array() && v->size() >= 2)
      vi = (*v)[0].dump() + "." + (*v)[1].dump();
  }
  std::string rev = jstr(j, { "smartctl", "git_revision", "date" });
  add(tr(S_D_SMARTCTL_VER), w(vi + (rev.empty() ? "" : " (" + rev + ")")));
  add(tr(S_D_EXIT), std::to_wstring(d.exit_status));
  SendMessageW(lv, WM_SETREDRAW, TRUE, 0);
}

static void fill_raw(const Drive & d, bool keep = false)
{
  static std::wstring shown;
  if (d.text.empty() && g_busy && d.read_ok) {
    SetWindowTextW(g_raw, tr(S_RAW_LOADING));
    shown.clear();
    return;
  }
  std::wstring t = utf8_to_w(shown_text(d)), r;
  r.reserve(t.size() + t.size() / 20);
  for (size_t i = 0; i < t.size(); i++) {
    if (t[i] == L'\n' && (i == 0 || t[i - 1] != L'\r'))
      r += L'\r';
    r += t[i];
  }
  if (keep && r == shown)
    return;                                      // keeps marked text
  shown = r;
  const LRESULT line = keep ? SendMessageW(g_raw, EM_GETFIRSTVISIBLELINE, 0, 0) : 0;
  const bool visible = g_tab_sel == 4;            // WM_SETREDRAW would show a hidden window
  if (visible)
    SendMessageW(g_raw, WM_SETREDRAW, FALSE, 0);
  SetWindowTextW(g_raw, r.c_str());
  if (line > 0)
    SendMessageW(g_raw, EM_LINESCROLL, 0, line);
  if (visible) {
    SendMessageW(g_raw, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(g_raw, nullptr, TRUE);
  }
}

static void update_selftest_controls()
{
  const Drive * d = (g_sel >= 0 && g_sel < (int)g_drives.size()) ? g_drives[g_sel].get() : nullptr;
  bool sup = d && d->selftest_supported && d->read_ok;
  bool run = d && d->selftest.running;
  sup = sup && !(d && (d->selftest.starting || d->selftest.rereading));
  const bool on[3] = { sup && !run, sup && !run && (d->is_nvme() || d->selftest_long_min != -1), run };
  // A disabled button must not keep the keyboard
  HWND focus = GetFocus();
  for (int i = 0; i < 3; i++) {
    if (!on[i] && g_st_btn[i] == focus)
      SetFocus(g_lv[1]);
    EnableWindow(g_st_btn[i], on[i]);
  }
  std::wstring label;
  if (run)
    label = fmt(tr(S_ST_RUNNING), d->selftest.percent_done >= 0 ? fmt_int(d->selftest.percent_done) : L"?");
  else if (d && d->selftest.text != StText::None)
    label = selftest_text(d->selftest);
  else if (d && !d->selftest_supported)
    label = tr(d->behind_raid() ? S_ST_RAID : S_ST_NOT_SUPPORTED);
  SetWindowTextW(g_st_label, label.c_str());
  SendMessageW(g_st_progress, PBM_SETPOS, run && d->selftest.percent_done >= 0 ? d->selftest.percent_done : 0, 0);
  ShowWindow(g_st_progress, (run && g_st_bar && g_tab_sel == 1) ? SW_SHOW : SW_HIDE);
}

static void show_selection(bool keep = false)    // keep: the same drive with new values
{
  InvalidateRect(g_summary, nullptr, FALSE);
  if (g_sel < 0 || g_sel >= (int)g_drives.size()) {
    for (HWND lv : g_lv)
      ListView_DeleteAllItems(lv);
    SetWindowTextW(g_raw, L"");
    update_selftest_controls();
    return;
  }
  const Drive & d = *g_drives[g_sel];
  { KeepView k(g_lv[0], keep); fill_attributes(d); }
  { KeepView k(g_lv[1], keep); fill_selftests(d); }
  { KeepView k(g_lv[2], keep); fill_errlog(d); }
  { KeepView k(g_lv[3], keep); fill_details(d); }
  fill_raw(d, keep);
  update_selftest_controls();
}

// ---------------------------------------------------------------------------
// Layout

static const int HEADER_H = 64, STATUS_H = 28, LIST_W = 310;

static int summary_height()
{
  const Drive * d = (g_sel >= 0 && g_sel < (int)g_drives.size()) ? g_drives[g_sel].get() : nullptr;
  int lines = d ? max(1, min(6, (int)d->findings.size())) : 1;
  int h = 18 + 116 + 16 + 64 + 14 + 22 + lines * 22 + (d && d->selftest.running ? 30 : 0) + 14;
  return S(h);
}

static void find_tab_color()
{
  g_tab_color = g_dark ? C_PANEL : GetSysColor(COLOR_WINDOW);
  if (HTHEME t = g_dark ? nullptr : OpenThemeData(g_tab, L"TAB")) {
    HDC screen = GetDC(nullptr), dc = CreateCompatibleDC(screen);
    HBITMAP bmp = CreateCompatibleBitmap(screen, 40, 40), old = (HBITMAP)SelectObject(dc, bmp);
    RECT r = { 0, 0, 40, 40 };
    if (SUCCEEDED(DrawThemeBackground(t, dc, 10 /* TABP_BODY */, 0, &r, nullptr))) {
      COLORREF c = GetPixel(dc, 20, 20);
      if (c != CLR_INVALID)
        g_tab_color = c;
    }
    SelectObject(dc, old);
    DeleteObject(bmp);
    DeleteDC(dc);
    ReleaseDC(nullptr, screen);
    CloseThemeData(t);
  }
  if (g_br_tab)
    DeleteObject(g_br_tab);
  g_br_tab = CreateSolidBrush(g_tab_color);
}

// Windows likes to move the old picture of a window along with it. The parts overlap while they are
// moved, so that would leave traces of buttons all over the place
static void move(HWND h, int x, int y, int w, int hh)
{
  SetWindowPos(h, nullptr, x, y, w, hh, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS | SWP_NOREDRAW);
}

static void layout()
{
  RECT rc;
  GetClientRect(g_hwnd, &rc);
  int W = rc.right, H = rc.bottom;
  int hh = S(HEADER_H), sh = S(STATUS_H), lw = S(LIST_W), m = S(12);

  // Header buttons (right aligned)
  HDC hdc = GetDC(g_hwnd);
  int x = W - m;
  for (int i = NUM_BTN - 1; i >= 0; i--) {
    wchar_t t[128];
    GetWindowTextW(g_btn[i], t, 128);
    SIZE sz = text_size(hdc, t, g_font_bold);
    int bw = sz.cx + S(28) + (i > 0 ? S(16) : 0);
    x -= bw;
    move(g_btn[i], x, (hh - S(36)) / 2, bw, S(36));
    x -= S(6);
  }
  ReleaseDC(g_hwnd, hdc);

  int top = hh + m, bottom = H - sh - m;
  move(g_list, m, top, lw, max(0, bottom - top));
  int rx = m + lw + m, rw = max(0, W - rx - m);
  int sumh = min(summary_height(), max(0, bottom - top - S(160)));
  move(g_summary, rx, top, rw, sumh);
  int ty = top + sumh + m;
  move(g_tab, rx, ty, rw, max(0, bottom - ty));

  RECT tr_ = { 0, 0, rw, max(0, bottom - ty) };
  TabCtrl_AdjustRect(g_tab, FALSE, &tr_);
  int cx = rx + tr_.left, cy = ty + tr_.top, cw = tr_.right - tr_.left, ch = tr_.bottom - tr_.top;
  for (int i = 0; i < 4; i++) {
    if (i == 1) {
      int bh = S(30), pad = S(6);
      int bx = cx + pad;
      for (int b = 0; b < 3; b++) {
        wchar_t t[128];
        GetWindowTextW(g_st_btn[b], t, 128);
        HDC dc = GetDC(g_hwnd);
        int bw = text_size(dc, t, g_font).cx + S(24);
        ReleaseDC(g_hwnd, dc);
        move(g_st_btn[b], bx, cy + pad, bw, bh);
        bx += bw + S(6);
      }
      // In a narrow window the text is more important than the bar, which is also in the summary
      g_st_bar = cx + cw - bx > S(330);
      const bool bar = g_st_bar && g_sel >= 0 && g_sel < (int)g_drives.size() && g_drives[g_sel]->selftest.running;
      ShowWindow(g_st_progress, bar && g_tab_sel == 1 ? SW_SHOW : SW_HIDE);
      move(g_st_label, bx + S(8), cy + pad + S(6), max(0, cx + cw - bx - S(16) - (bar ? S(120) : 0)), S(20));
      move(g_st_progress, cx + cw - S(120) - pad, cy + pad + S(7), S(120), S(16));
      move(g_lv[1], cx, cy + bh + 2 * pad, cw, max(0, ch - bh - 2 * pad));
    }
    else
      move(g_lv[i], cx, cy, cw, ch);
  }
  move(g_raw, cx, cy, cw, ch);
  RedrawWindow(g_hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);
}

static void show_tab(int t)
{
  g_tab_sel = t;
  for (int i = 0; i < 4; i++)
    ShowWindow(g_lv[i], i == t ? SW_SHOW : SW_HIDE);
  for (HWND b : g_st_btn)
    ShowWindow(b, t == 1 ? SW_SHOW : SW_HIDE);
  ShowWindow(g_st_label, t == 1 ? SW_SHOW : SW_HIDE);
  ShowWindow(g_raw, t == 4 ? SW_SHOW : SW_HIDE);
  update_selftest_controls();
}

// ---------------------------------------------------------------------------
// Texts (language)

static void apply_texts()
{
  const StrId btn[NUM_BTN] = { S_REFRESH, S_SAVE, S_OPTIONS, S_LANGUAGE, S_ABOUT };
  for (int i = 0; i < NUM_BTN; i++) {
    SetWindowTextW(g_btn[i], tr(btn[i]));
  }
  const StrId tabs[5] = { S_TAB_ATTR, S_TAB_SELFTEST, S_TAB_ERRLOG, S_TAB_DETAILS, S_TAB_RAW };
  for (int i = 0; i < 5; i++) {
    TCITEMW ti = {};
    ti.mask = TCIF_TEXT;
    ti.pszText = (LPWSTR)tr(tabs[i]);
    TabCtrl_SetItem(g_tab, i, &ti);
  }
  SetWindowTextW(g_st_btn[0], tr(S_ST_SHORT));
  SetWindowTextW(g_st_btn[1], tr(S_ST_LONG));
  SetWindowTextW(g_st_btn[2], tr(S_ST_ABORT));
  // Re-evaluate findings in the new language
  for (auto & d : g_drives) {
    const SelfTestState st = d->selftest;       // newer than the data
    analyze_drive(*d);
    d->selftest = st;
  }
  layout();
  show_selection();
  InvalidateRect(g_list, nullptr, TRUE);
}

static void set_status(const std::wstring & s)
{
  g_status = s;
  RECT rc;
  GetClientRect(g_hwnd, &rc);
  rc.top = rc.bottom - S(STATUS_H);
  InvalidateRect(g_hwnd, &rc, FALSE);
}

static std::wstring g_read_time;   // when the drives were read

static void status_found()
{
  if (g_drives.empty())
    set_status(tr(S_STAT_NONE));
  else {
    std::wstring s = fmt(tr(g_drives.size() == 1 ? S_STAT_FOUND_ONE : S_STAT_FOUND), fmt_int((int64_t)g_drives.size()), g_read_time);
    const auto asleep = std::count_if(g_drives.begin(), g_drives.end(), [](const auto & d) { return d->asleep; });
    if (asleep)
      s += L" – " + fmt(tr(S_STAT_ASLEEP), fmt_int(asleep));
    if (!g_demo_dir.empty())
      s = fmt(tr(S_STAT_DEMO), g_demo_dir) + L" – " + s;
    set_status(s);
  }
}

// ---------------------------------------------------------------------------
// Rating changes: event log of Windows, sound

static const wchar_t * const EVENT_SOURCE = L"DriveToolbox";
static const wchar_t * const RATINGS = L"\\Ratings";      // last rating of every drive that went to the event log

// Tells the Event Viewer where the text comes from. EventCreate.exe is part of Windows and has a
// message table with "%1" for the IDs 1 to 1000
static bool register_event_source()
{
  HKEY k;
  if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, (std::wstring(L"SYSTEM\\CurrentControlSet\\Services\\EventLog\\Application\\") + EVENT_SOURCE).c_str(),
                      0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) != ERROR_SUCCESS)
    return false;
  static const wchar_t file[] = L"%SystemRoot%\\System32\\EventCreate.exe";
  const DWORD types = EVENTLOG_ERROR_TYPE | EVENTLOG_WARNING_TYPE | EVENTLOG_INFORMATION_TYPE;
  bool ok = RegSetValueExW(k, L"EventMessageFile", 0, REG_EXPAND_SZ, (const BYTE *)file, sizeof(file)) == ERROR_SUCCESS &&
            RegSetValueExW(k, L"TypesSupported", 0, REG_DWORD, (const BYTE *)&types, sizeof(types)) == ERROR_SUCCESS;
  RegCloseKey(k);
  return ok;
}

// Name in the registry: does not show the serial number
static std::wstring rating_key(const Drive & d)
{
  // Some USB adapters have the same serial number for everybody
  const auto same = std::count_if(g_drives.begin(), g_drives.end(), [&](const auto & o) { return o->model == d.model && o->serial == d.serial; });
  uint64_t h = 14695981039346656037ull;         // FNV-1a
  for (unsigned char c : w_to_utf8(d.model + L"|" + d.serial + (d.serial.empty() || same > 1 ? L"|" + utf8_to_w(d.id) : L"")))
    h = (h ^ c) * 1099511628211ull;
  wchar_t b[20];
  swprintf(b, 20, L"%08X%08X", (unsigned)(h >> 32), (unsigned)h);
  return b;
}

// Good again only if it is some degrees below the limit
static bool not_cooled_down(const Drive & d) { return d.temp_warn > 0 && d.temperature > d.temp_warn - 4; }

static void log_rating(const Drive & d)
{
  // "Unknown" is mostly a drive that did not answer this once
  if (!g_eventlog || !g_demo_dir.empty() || d.rating == Health::Unknown)
    return;
  const std::wstring key = rating_key(d);
  // The value: rating, and RATING_HOT if the temperature was the only reason. note_rating() knows that only as long as
  // the program runs, but a scheduled task starts it anew every time
  const DWORD RATING_HOT = 0x10;
  const DWORD saved = load_setting_dword(key.c_str(), 0, RATINGS), before = std::min<DWORD>(saved & 0x0f, 2);
  const DWORD now = (DWORD)d.rating;
  if (now == (DWORD)Health::Good && (saved & RATING_HOT) && not_cooled_down(d))
    return;
  const DWORD hot = d.only_hot || (d.rating == Health::Caution && d.health == Health::Good) ? RATING_HOT : 0;
  if (now == before) {
    if (saved != (now | hot))
      save_setting_dword(key.c_str(), now | hot, RATINGS);
    return;
  }
  std::wstring t = d.model + L" – " + d.name_letters() + L"\r\n";
  if (!d.serial.empty())
    t += std::wstring(tr(S_SERIAL)) + L": " + shown_serial(d) + L"\r\n";
  t += fmt(tr(S_EV_CHANGED), health_text((Health)before), health_text(d.rating)) + L"\r\n";
  for (const auto & f : d.findings)
    t += L"\r\n- " + f.text;
  // IDs 100 = good again, 101 = caution, 102 = bad
  static const WORD type[] = { EVENTLOG_INFORMATION_TYPE, EVENTLOG_WARNING_TYPE, EVENTLOG_ERROR_TYPE };
  register_event_source();
  HANDLE h = RegisterEventSourceW(nullptr, EVENT_SOURCE);
  if (!h)
    return;
  const wchar_t * str = t.c_str();
  // Remembered only if it has been written, otherwise the next refresh tries again
  if (ReportEventW(h, type[now], 0, 100 + now, nullptr, 1, 0, &str, nullptr))
    save_setting_dword(key.c_str(), now | hot, RATINGS);
  DeregisterEventSource(h);
}

// Remembers the rating of a drive as long as the program runs. Returns true if it is worse than before.
// A drive that cannot be read any more counts as worse, one that is not there any more does not (USB)
static bool note_rating(Drive & d)
{
  struct Known { std::wstring serial; Health rating; bool only_hot, lost; };
  static std::map<std::string, Known> known;
  d.rating = d.health;
  auto k = known.find(d.id);
  if (d.asleep) {
    if (k != known.end())
      d.rating = k->second.rating;
    return false;
  }
  if (!d.read_ok) {
    const bool worse = k != known.end() && !k->second.lost;
    if (worse)
      k->second.lost = true;
    return worse;
  }
  if (d.health == Health::Unknown)
    return false;
  if (k != known.end() && k->second.serial != d.serial)
    k = known.erase(k), k = known.end();        // another drive with the same name
  const bool still_hot = k != known.end() && k->second.only_hot && d.health == Health::Good && not_cooled_down(d);
  if (still_hot)
    d.rating = Health::Caution;
  const bool worse = k != known.end() && (int)d.rating > (int)k->second.rating;
  known[d.id] = { d.serial, d.rating, d.only_hot || still_hot, false };
  return worse;
}

static void alarm()
{
  if (g_sound)
    MessageBeep(MB_ICONWARNING);
  if (GetForegroundWindow() != g_hwnd) {
    FLASHWINFO f = { sizeof(f), g_hwnd, FLASHW_ALL | FLASHW_TIMERNOFG, 0, 0 };
    FlashWindowEx(&f);
  }
}

// ---------------------------------------------------------------------------
// Actions

static void arm_auto_refresh(UINT ms = 0)       // ms: try again soon
{
  if (g_auto_min > 0)
    SetTimer(g_hwnd, TIMER_AUTO, ms ? ms : g_auto_min * 60000u, nullptr);
  else
    KillTimer(g_hwnd, TIMER_AUTO);
}

static void refresh(bool automatic = false)
{
  if (g_busy)
    return;
  arm_auto_refresh();
  if (g_demo_dir.empty() && GetFileAttributesW(g_smartctl.c_str()) == INVALID_FILE_ATTRIBUTES) {
    set_status(fmt(tr(S_STAT_NOSMARTCTL), g_smartctl));
    if (!g_export_file.empty())
      PostQuitMessage(1);
    else if (g_splash)
      PostMessageW(g_hwnd, WM_APP_PHASE1, g_generation, (LPARAM)new DriveList());
    return;
  }
  // The current drives stay visible until the new ones have been read
  g_busy = true;
  g_generation++;
  g_prog_done = g_prog_total = 0;
  g_prog_phase = 1;
  g_prog_name.clear();
  if (GetFocus() == g_btn[0])
    SetFocus(g_list);                           // a disabled button must not keep the keyboard
  EnableWindow(g_btn[0], FALSE);
  SetTimer(g_hwnd, TIMER_ANIM, 40, nullptr);
  set_status(tr(S_STAT_SCAN));
  int gen = g_generation;
  HWND hwnd = g_hwnd;
  std::set<std::string> dozing;                 // only drives with values that can stay
  if (automatic)
    for (auto & d : g_drives)
      if (d->read_ok && !d->is_nvme())
        dozing.insert(d->id);
  g_automatic = automatic;
  g_read_lang = current_language();
  const std::set<std::string> skip = automatic ? g_twins : std::set<std::string>();
  std::thread([=] { worker_refresh(hwnd, gen, dozing, skip); }).detach();
}

static void do_export(ExportFormat f)
{
  if (g_drives.empty())
    return;
  if (g_busy) {
    // Text output may still be missing: save as soon as reading is done
    g_pending_export = (int)f;
    set_status(tr(S_EXPORT_PENDING));
    return;
  }
  const wchar_t * ext = f == ExportFormat::Html ? L"html" : f == ExportFormat::Text ? L"txt" : f == ExportFormat::Json ? L"json" : L"csv";
  const wchar_t * filter = f == ExportFormat::Html ? L"HTML (*.html)\0*.html\0\0" : f == ExportFormat::Text ? L"Text (*.txt)\0*.txt\0\0"
                         : f == ExportFormat::Json ? L"JSON (*.json)\0*.json\0\0" : L"CSV (*.csv)\0*.csv\0\0";
  std::wstring def = std::wstring(L"DriveToolbox_") + computer_name() + L"_" + now_string(true) + L"." + ext;
  wchar_t file[MAX_PATH * 2];
  wcscpy_s(file, def.c_str());
  OPENFILENAMEW ofn = { sizeof(ofn) };
  ofn.hwndOwner = g_hwnd;
  ofn.lpstrFilter = filter;
  ofn.lpstrFile = file;
  ofn.nMaxFile = MAX_PATH * 2;
  ofn.lpstrDefExt = ext;
  ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
  if (!GetSaveFileNameW(&ofn))
    return;
  std::vector<const Drive *> list;
  for (auto & d : g_drives)
    list.push_back(d.get());
  std::wstring err;
  if (export_drives(f, file, list, err)) {
    set_status(fmt(tr(S_EXPORT_OK), file));
    if (f == ExportFormat::Html)
      open_for_user(g_hwnd, file);
  }
  else
    MessageBoxW(g_hwnd, fmt(tr(S_EXPORT_FAIL), err).c_str(), APP_NAME_W, MB_ICONERROR);
}

static void save_image()
{
  // First the picture, then the question for the file name, which would cover the window
  RECT rc;
  GetClientRect(g_hwnd, &rc);
  RedrawWindow(g_hwnd, nullptr, nullptr, RDW_UPDATENOW | RDW_ALLCHILDREN);
  HDC dc = GetDCEx(g_hwnd, nullptr, DCX_CACHE), mem = CreateCompatibleDC(dc);    // with the controls in the window
  HBITMAP bmp = CreateCompatibleBitmap(dc, max(1, (int)rc.right), max(1, (int)rc.bottom));
  HGDIOBJ old = SelectObject(mem, bmp);
  BOOL ok = BitBlt(mem, 0, 0, rc.right, rc.bottom, dc, 0, 0, SRCCOPY);
  SelectObject(mem, old);
  DeleteDC(mem);
  ReleaseDC(g_hwnd, dc);

  std::wstring def = std::wstring(L"DriveToolbox_") + computer_name() + L"_" + now_string(true) + L".png";
  wchar_t file[MAX_PATH * 2];
  wcscpy_s(file, def.c_str());
  OPENFILENAMEW ofn = { sizeof(ofn) };
  ofn.hwndOwner = g_hwnd;
  ofn.lpstrFilter = L"PNG (*.png)\0*.png\0\0";
  ofn.lpstrFile = file;
  ofn.nMaxFile = MAX_PATH * 2;
  ofn.lpstrDefExt = L"png";
  ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
  if (!ok || GetSaveFileNameW(&ofn)) {
    static const CLSID png = { 0x557cf406, 0x1a04, 0x11d3, { 0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e } };
    if (ok) {
      Gdiplus::Bitmap b(bmp, nullptr);
      ok = b.Save(file, &png, nullptr) == Gdiplus::Ok;
    }
    if (ok)
      set_status(fmt(tr(S_EXPORT_OK), file));
    else
      MessageBoxW(g_hwnd, fmt(tr(S_EXPORT_FAIL), file).c_str(), APP_NAME_W, MB_ICONERROR);
  }
  DeleteObject(bmp);
}

static void toggle_eventlog()
{
  if (!g_eventlog && !register_event_source()) {
    MessageBoxW(g_hwnd, tr(S_EV_FAIL), APP_NAME_W, MB_ICONWARNING);
    return;
  }
  g_eventlog = !g_eventlog;
  save_setting_dword(L"EventLog", g_eventlog);
  if (g_eventlog) {
    // What happened while this was off is not known: start again, with the drives that are not good now
    RegDeleteTreeW(HKEY_CURRENT_USER, (std::wstring(REG_KEY) + RATINGS).c_str());
    for (auto & d : g_drives)
      log_rating(*d);
  }
}

// Update the drive database of smartctl. Nothing goes over the network without this question
static void ask_db_update()
{
  if (!g_demo_dir.empty() || g_busy) {
    MessageBoxW(g_hwnd, tr(g_busy ? S_BUSY : S_DEMO_NO_ACTION), APP_NAME_W, MB_ICONINFORMATION);
    return;
  }
  std::wstring v = drivedb_version(drivedb_file(g_smartctl));
  if (MessageBoxW(g_hwnd, fmt(tr(S_DB_ASK), v.empty() ? tr(S_NA) : v).c_str(), APP_NAME_W, MB_ICONQUESTION | MB_YESNO) != IDYES || g_busy)
    return;
  g_busy = true;                    // no smartctl may read the database while it is replaced
  g_prog_done = g_prog_total = 0;
  if (GetFocus() == g_btn[0])
    SetFocus(g_list);                           // a disabled button must not keep the keyboard
  EnableWindow(g_btn[0], FALSE);
  SetTimer(g_hwnd, TIMER_ANIM, 40, nullptr);
  set_status(tr(S_DB_RUNNING));
  HWND hwnd = g_hwnd;
  std::wstring exe = g_smartctl;
  std::thread([=] {
    auto detail = new std::wstring;
    DbUpdate r = update_drivedb(exe, *detail);
    PostMessageW(hwnd, WM_APP_DBDONE, (WPARAM)r, (LPARAM)detail);
  }).detach();
}

static void db_update_done(DbUpdate r, const std::wstring & detail)
{
  g_busy = false;
  KillTimer(g_hwnd, TIMER_ANIM);
  EnableWindow(g_btn[0], TRUE);
  status_found();
  const StrId t = r == DbUpdate::Updated ? S_DB_UPDATED : r == DbUpdate::Current ? S_DB_CURRENT : r == DbUpdate::Download ? S_DB_E_DOWNLOAD :
                  r == DbUpdate::Signature ? S_DB_E_SIGNATURE : r == DbUpdate::Rejected ? S_DB_E_REJECTED : S_DB_E_WRITE;
  const bool good = r == DbUpdate::Updated || r == DbUpdate::Current;
  MessageBoxW(g_hwnd, fmt(tr(t), detail).c_str(), APP_NAME_W, good ? MB_ICONINFORMATION : MB_ICONWARNING);
  find_db_arg();
  if (r == DbUpdate::Updated)
    refresh();                      // also saves what is still waiting to be saved
  else if (g_pending_export >= 0) {
    int f = g_pending_export;
    g_pending_export = -1;
    do_export((ExportFormat)f);
  }
}

static void power_dialog();

static void popup_menu(int btn)
{
  HMENU m = CreatePopupMenu();
  if (btn == 1) {
    AppendMenuW(m, MF_STRING, IDM_SAVE_HTML, tr(S_SAVE_HTML));
    AppendMenuW(m, MF_STRING, IDM_SAVE_TEXT, tr(S_SAVE_TEXT));
    AppendMenuW(m, MF_STRING, IDM_SAVE_JSON, tr(S_SAVE_JSON));
    AppendMenuW(m, MF_STRING, IDM_SAVE_CSV, tr(S_SAVE_CSV));
    if (g_drives.empty())
      for (int i = IDM_SAVE_HTML; i <= IDM_SAVE_CSV; i++)
        EnableMenuItem(m, i, MF_GRAYED);
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, IDM_SAVE_IMAGE, tr(S_SAVE_IMAGE));
  }
  else if (btn == 2) {
    HMENU a = CreatePopupMenu();
    int i = 0;
    for (int min : AUTO_MINUTES) {
      AppendMenuW(a, MF_STRING | (min == g_auto_min ? MF_CHECKED : 0), IDM_OP_AUTO_FIRST + i++,
                  min ? fmt(tr(S_OP_MINUTES), fmt_int(min)).c_str() : tr(S_OP_OFF));
    }
    AppendMenuW(m, MF_POPUP, (UINT_PTR)a, tr(S_OP_AUTO));       // belongs to m now
    AppendMenuW(m, MF_STRING | (g_sound ? MF_CHECKED : 0), IDM_OP_SOUND, tr(S_OP_SOUND));
    AppendMenuW(m, MF_STRING | (g_eventlog ? MF_CHECKED : 0), IDM_OP_EVENTLOG, tr(S_OP_EVENTLOG));
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING | (g_hide_serials ? MF_CHECKED : 0), IDM_OP_HIDE, tr(S_OP_HIDE));
    HMENU t = CreatePopupMenu();
    const StrId names[] = { S_LANG_AUTO, S_TH_LIGHT, S_TH_DARK };
    for (int n = TH_AUTO; n <= TH_DARK; n++)
      AppendMenuW(t, MF_STRING | (n == g_theme ? MF_CHECKED : 0), IDM_OP_THEME_FIRST + n, tr(names[n]));
    AppendMenuW(m, MF_POPUP, (UINT_PTR)t, tr(S_OP_THEME));
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    const bool power = g_sel >= 0 && g_sel < (int)g_drives.size() && has_power_settings(*g_drives[g_sel]);
    AppendMenuW(m, MF_STRING | (power ? 0 : MF_GRAYED), IDM_OP_POWER, tr(S_OP_POWER));
  }
  else if (btn == 3) {
    int setting = get_language_setting();
    AppendMenuW(m, MF_STRING | (setting < 0 ? MF_CHECKED : 0), IDM_LANG_AUTO, tr(S_LANG_AUTO));
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    for (int i = 0; i < L_COUNT; i++)
      AppendMenuW(m, MF_STRING | (setting == i ? MF_CHECKED : 0), IDM_LANG_FIRST + i, lang_name(i));
  }
  else if (btn == 4) {
    AppendMenuW(m, MF_STRING | (g_busy ? MF_GRAYED : 0), IDM_DB_UPDATE, tr(S_DB_MENU));
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, IDM_ABOUT, (std::wstring(tr(S_ABOUT)) + L"…").c_str());
  }
  RECT r;
  GetWindowRect(g_btn[btn], &r);
  TPMPARAMS tpm = { sizeof(tpm), r };
  TrackPopupMenuEx(m, TPM_LEFTALIGN | TPM_TOPALIGN | TPM_VERTICAL, r.left, r.bottom, g_hwnd, &tpm);
  DestroyMenu(m);
}

// ---------------------------------------------------------------------------
// Dialogs

static void dark_title(HWND h);

static void theme_dialog(HWND dlg)
{
  if (!g_dark)
    return;
  dark_title(dlg);
  EnumChildWindows(dlg, [](HWND c, LPARAM) -> BOOL {
    wchar_t cls[32] = L"";
    GetClassNameW(c, cls, 32);
    if (!_wcsicmp(cls, L"Button") || !_wcsicmp(cls, TRACKBAR_CLASSW))
      SetWindowTheme(c, L"DarkMode_Explorer", nullptr);
    if (!_wcsicmp(cls, WC_LINK)) {              // links take the colour of dialog_color() then
      LITEM it = {};
      it.mask = LIF_ITEMINDEX | LIF_STATE;
      it.state = it.stateMask = LIS_DEFAULTCOLORS;
      SendMessageW(c, LM_SETITEM, 0, (LPARAM)&it);
    }
    return TRUE;
  }, 0);
}

// WM_CTLCOLOR... of a dialog, 0 = as usual
static INT_PTR dialog_color(UINT msg, WPARAM wp, LPARAM lp)
{
  if (!g_dark || (msg != WM_CTLCOLORDLG && msg != WM_CTLCOLORSTATIC && msg != WM_CTLCOLORBTN))
    return 0;
  wchar_t cls[32] = L"";
  GetClassNameW((HWND)lp, cls, 32);
  SetTextColor((HDC)wp, _wcsicmp(cls, WC_LINK) ? C_TEXT : C_INFO);
  SetBkColor((HDC)wp, C_PANEL);
  SetDCBrushColor((HDC)wp, C_PANEL);
  return (INT_PTR)GetStockObject(DC_BRUSH);     // a control that deletes its brush does no harm this way
}

// ---------------------------------------------------------------------------
// APM and AAM of hard disks

struct PowerResult { bool apm, ok; std::wstring msg; json now; };   // now: values read after the change
struct PowerDlg { std::wstring args, name; json j; bool busy; };

static void power_show(HWND dlg, const PowerDlg & p, bool move_sliders)
{
  for (bool apm : { true, false }) {
    const int b = apm ? IDC_PM_APM : IDC_PM_AAM;
    const char * key = apm ? "ata_apm" : "ata_aam";
    const bool has = jget(p.j, { key }) != nullptr;
    const int level = power_level(p.j, key), best = apm ? -1 : (int)jint(p.j, { key, "recommended_level" });
    HWND sl = GetDlgItem(dlg, b + PM_SLIDER);
    if (move_sliders)
      SendMessageW(sl, TBM_SETPOS, TRUE, level >= 0 ? level : 254);
    const int pos = (int)SendMessageW(sl, TBM_GETPOS, 0, 0);
    std::wstring t = has ? power_level_text(apm, level) : tr(S_NA);
    if (has && pos != level)
      t += L"\n→ " + power_level_text(apm, pos);
    else if (has && best >= 128 && best <= 254)
      t += L"\n" + fmt(tr(S_PM_RECOMMENDED), std::to_wstring(best));
    if (p.busy && has)
      t = tr(S_PM_WAIT);
    SetDlgItemTextW(dlg, b + PM_VALUE, t.c_str());
    EnableWindow(sl, has && !p.busy);
    EnableWindow(GetDlgItem(dlg, b + PM_SET), has && !p.busy && pos != level);
    EnableWindow(GetDlgItem(dlg, b + PM_OFF), has && !p.busy && level >= 0);
  }
  EnableWindow(GetDlgItem(dlg, IDCANCEL), !p.busy);
}

static void power_set(HWND dlg, PowerDlg & p, bool apm, int level)   // level -1 = switch off
{
  p.busy = true;
  SetFocus(dlg);                                // the button is disabled now
  power_show(dlg, p, false);
  const std::wstring dev = p.args;
  std::thread([=] {
    auto r = new PowerResult{ apm, false, L"", json() };
    try {
      std::string out;
      unsigned code = 0;
      const std::wstring what = apm ? L"apm," : L"aam,";
      const bool ran = run_smartctl(L"-s " + what + (level < 0 ? L"off" : std::to_wstring(level)) + L" " + dev, out, code);
      if (!ran || (code & 0x07)) {
        const size_t s = out.find("=== START");
        r->msg = utf8_to_w(s == std::string::npos ? out : out.substr(s)).substr(0, 1000);
      }
      // The drive decides what it makes of it, so ask again
      if (run_smartctl(L"-g aam -g apm -j " + dev, out, code) && !(code & 0x03))
        r->now = json::parse(strip_to_json(out));
      r->ok = r->msg.empty() && r->now.is_object() && power_level(r->now, apm ? "ata_apm" : "ata_aam") == level;
    }
    catch (...) {}
    PostMessageW(dlg, WM_APP_POWERDONE, 0, (LPARAM)r);
  }).detach();
}

static INT_PTR CALLBACK power_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
  if (INT_PTR b = dialog_color(msg, wp, lp))
    return b;
  PowerDlg * p = (PowerDlg *)GetWindowLongPtrW(dlg, DWLP_USER);
  switch (msg) {
    case WM_INITDIALOG: {
      p = (PowerDlg *)lp;
      SetWindowLongPtrW(dlg, DWLP_USER, lp);
      std::wstring title = tr(S_OP_POWER);
      SetWindowTextW(dlg, title.substr(0, title.size() - 1).c_str());   // without "…"
      SetDlgItemTextW(dlg, IDC_PM_DRIVE, p->name.c_str());
      SetDlgItemTextW(dlg, IDC_PM_HINT, tr(S_PM_HINT));
      SetDlgItemTextW(dlg, IDCANCEL, tr(S_PM_CLOSE));
      for (bool apm : { true, false }) {
        const int b = apm ? IDC_PM_APM : IDC_PM_AAM;
        SetDlgItemTextW(dlg, b + PM_TITLE, tr(apm ? S_APM : S_AAM));
        SetDlgItemTextW(dlg, b + PM_LEFT, tr(apm ? S_PM_SAVING : S_PM_QUIET));
        SetDlgItemTextW(dlg, b + PM_RIGHT, tr(S_PM_FAST));
        SetDlgItemTextW(dlg, b + PM_SET, tr(S_PM_SET));
        SetDlgItemTextW(dlg, b + PM_OFF, tr(S_PM_DISABLE));
        SendDlgItemMessageW(dlg, b + PM_SLIDER, TBM_SETRANGE, FALSE, MAKELPARAM(apm ? 1 : 128, 254));
        SendDlgItemMessageW(dlg, b + PM_SLIDER, TBM_SETPAGESIZE, 0, 16);
      }
      theme_dialog(dlg);
      power_show(dlg, *p, true);
      return TRUE;
    }
    case WM_HSCROLL:
      power_show(dlg, *p, false);
      return TRUE;
    case WM_APP_POWERDONE: {
      std::unique_ptr<PowerResult> r((PowerResult *)lp);
      p->busy = false;
      if (r->now.is_object())
        for (const char * key : { "ata_apm", "ata_aam" })
          if (const json * v = jget(r->now, { key }))
            p->j[key] = *v;
      power_show(dlg, *p, r->ok);
      SetFocus(GetDlgItem(dlg, IDCANCEL));
      if (!r->ok)
        MessageBoxW(dlg, (std::wstring(tr(S_PM_FAIL)) + (r->msg.empty() ? L"" : L"\n\n" + r->msg)).c_str(), APP_NAME_W, MB_ICONWARNING);
      return TRUE;
    }
    case WM_COMMAND: {
      const int id = LOWORD(wp);
      if (id == IDCANCEL && !p->busy)
        EndDialog(dlg, 0);
      else if (!p->busy)
        for (bool apm : { true, false }) {
          const int b = apm ? IDC_PM_APM : IDC_PM_AAM;
          if (id == b + PM_SET)
            power_set(dlg, *p, apm, (int)SendDlgItemMessageW(dlg, b + PM_SLIDER, TBM_GETPOS, 0, 0));
          else if (id == b + PM_OFF)
            power_set(dlg, *p, apm, -1);
        }
      return TRUE;
    }
  }
  return FALSE;
}

static void power_dialog()
{
  if (g_sel < 0 || g_sel >= (int)g_drives.size())
    return;
  if (!g_demo_dir.empty() || g_busy) {
    MessageBoxW(g_hwnd, tr(g_busy ? S_BUSY : S_DEMO_NO_ACTION), APP_NAME_W, MB_ICONINFORMATION);
    return;
  }
  const Drive & d = *g_drives[g_sel];
  if (!has_power_settings(d))                    // the selection may have changed while the menu was open
    return;
  const std::string dev = d.id;
  PowerDlg p = { dev_args(d), d.model + L" – " + d.name_letters(), json::object(), false };
  for (const char * key : { "ata_apm", "ata_aam" })
    if (const json * v = jget(d.j, { key }))
      p.j[key] = *v;
  DialogBoxParamW(g_inst, MAKEINTRESOURCEW(IDD_POWER), g_hwnd, power_proc, (LPARAM)&p);
  if (Drive * now = find_drive(dev)) {
    for (auto it = p.j.begin(); it != p.j.end(); ++it)
      now->j[it.key()] = it.value();
    show_selection(true);
  }
}

// ---------------------------------------------------------------------------
// About dialog

static INT_PTR CALLBACK about_proc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)
{
  if (INT_PTR b = dialog_color(msg, wp, lp))
    return b;
  switch (msg) {
    case WM_INITDIALOG: {
      SetWindowTextW(dlg, tr(S_ABOUT));
      SetDlgItemTextW(dlg, IDC_AB_NAME, L"FixSomeBits DriveToolbox");
      SetDlgItemTextW(dlg, IDC_AB_VERSION, fmt(tr(S_AB_VERSION), APP_VERSION_W).c_str());
      SetDlgItemTextW(dlg, IDC_AB_DESC, tr(S_APPDESC));
      SetDlgItemTextW(dlg, IDC_AB_COPY, L"(c) 2026 Markus Debus");
      std::wstring link = std::wstring(L"<a href=\"") + APP_REPO_URL + L"\">" + APP_REPO_URL + L"</a>";
      SetDlgItemTextW(dlg, IDC_AB_LINK, link.c_str());
      SetDlgItemTextW(dlg, IDC_AB_USES, tr(S_AB_USES));
      SetDlgItemTextW(dlg, IDC_AB_SMLINK, L"<a href=\"https://www.smartmontools.org\">https://www.smartmontools.org</a>");
      SetDlgItemTextW(dlg, IDC_AB_SMVER, fmt(tr(S_AB_SMARTCTL), g_smartctl_version.empty() ? tr(S_NA) : g_smartctl_version).c_str());
      std::wstring dbv = drivedb_version(drivedb_file(g_smartctl));
      SetDlgItemTextW(dlg, IDC_AB_DBVER, fmt(tr(S_AB_DB), dbv.empty() ? tr(S_NA) : dbv).c_str());
      SetDlgItemTextW(dlg, IDC_AB_LICENSE, tr(S_AB_LICENSE));
      HFONT f = make_font(130, FW_SEMIBOLD);
      SendDlgItemMessageW(dlg, IDC_AB_NAME, WM_SETFONT, (WPARAM)f, TRUE);
      SetPropW(dlg, L"font", f);
      theme_dialog(dlg);
      return TRUE;
    }
    case WM_NOTIFY: {
      NMHDR * n = (NMHDR *)lp;
      if ((n->idFrom == IDC_AB_LINK || n->idFrom == IDC_AB_SMLINK) && (n->code == NM_CLICK || n->code == NM_RETURN)) {
        PNMLINK l = (PNMLINK)lp;
        open_for_user(dlg, l->item.szUrl);
        return TRUE;
      }
      break;
    }
    case WM_COMMAND:
      if (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL) {
        HFONT f = (HFONT)GetPropW(dlg, L"font");
        if (f) DeleteObject(f);
        RemovePropW(dlg, L"font");
        EndDialog(dlg, 0);
        return TRUE;
      }
      break;
  }
  return FALSE;
}

// ---------------------------------------------------------------------------
// Painting: main window (header, status bar)

static void draw_progress(HDC hdc, const RECT & r, int done, int total, COLORREF track, COLORREF fill);

// App icon as logo (header and start dialog), so logo and icon always match
static void draw_app_icon(HDC hdc, int x, int y, int size)
{
  HICON ic = (HICON)LoadImageW(g_inst, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, size, size, LR_DEFAULTCOLOR);
  if (ic) {
    DrawIconEx(hdc, x, y, ic, size, size, 0, nullptr, DI_NORMAL);
    DestroyIcon(ic);
  }
}

static void paint_main(HDC hdc, const RECT & rc)
{
  HBRUSH bg = CreateSolidBrush(C_BG);
  FillRect(hdc, &rc, bg);
  DeleteObject(bg);

  RECT hr = { 0, 0, rc.right, S(HEADER_H) };
  HBRUSH hb = CreateSolidBrush(C_HEADER);
  FillRect(hdc, &hr, hb);
  DeleteObject(hb);

  // Logo: small rounded square with drive symbol
  int ls = S(36), lx = S(16), ly = (S(HEADER_H) - ls) / 2;
  draw_app_icon(hdc, lx, ly, ls);

  RECT tr_ = { lx + ls + S(12), 0, rc.right, S(HEADER_H) / 2 + S(6) };
  draw_text(hdc, L"DriveToolbox", tr_, g_font_header, RGB(255, 255, 255), DT_LEFT | DT_BOTTOM | DT_SINGLELINE);
  RECT sr = { lx + ls + S(12), S(HEADER_H) / 2 + S(6), rc.right, S(HEADER_H) };
  draw_text(hdc, L"FixSomeBits", sr, g_font_small, RGB(0x94, 0xA3, 0xB8), DT_LEFT | DT_TOP | DT_SINGLELINE);

  // Status bar
  RECT st = { 0, rc.bottom - S(STATUS_H), rc.right, rc.bottom };
  HBRUSH sb = CreateSolidBrush(C_STATUS);
  FillRect(hdc, &st, sb);
  DeleteObject(sb);
  st.left += S(14);
  std::wstring s = g_status;
  st.right -= S(270);
  draw_text(hdc, s, st, g_font_small, C_TEXT2, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
  RECT vr = { 0, rc.bottom - S(STATUS_H), rc.right - S(14), rc.bottom };
  draw_text(hdc, std::wstring(L"v") + APP_VERSION_W, vr, g_font_small, C_TEXT2, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
  if (g_busy) {
    int cy = rc.bottom - S(STATUS_H) / 2;
    RECT pb = { rc.right - S(70) - S(180), cy - S(4), rc.right - S(70), cy + S(4) };
    draw_progress(hdc, pb, g_prog_done, g_prog_total, C_TRACK, C_INFO);
  }
}

static void draw_header_button(const DRAWITEMSTRUCT * di)
{
  int idx = (int)di->CtlID - IDC_BTN_REFRESH;
  RECT r = di->rcItem;
  HDC hdc = di->hDC;
  HBRUSH hb = CreateSolidBrush(C_HEADER);
  FillRect(hdc, &r, hb);
  DeleteObject(hb);
  bool pressed = di->itemState & ODS_SELECTED;
  bool disabled = di->itemState & ODS_DISABLED;
  COLORREF bg = pressed ? C_HEADER_PR : (g_hot_btn == idx ? C_HEADER_HI : RGB(0x27, 0x34, 0x49));
  if (idx == 0)
    bg = disabled ? RGB(0x33, 0x41, 0x55) :
         pressed ? RGB(0x02, 0x84, 0xC7) : (g_hot_btn == idx ? RGB(0x0E, 0xA5, 0xE9) : RGB(0x02, 0x84, 0xC7));
  fill_round(hdc, r, S(6), bg);
  wchar_t t[128];
  GetWindowTextW(di->hwndItem, t, 128);
  COLORREF fg = disabled ? RGB(0x94, 0xA3, 0xB8) : RGB(255, 255, 255);
  bool drop = idx > 0;
  RECT tr_ = r;
  if (drop)
    tr_.right -= S(16);
  draw_text(hdc, t, tr_, g_font_bold, fg, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
  if ((di->itemState & ODS_FOCUS) && !(di->itemState & ODS_NOFOCUSRECT)) {
    RECT f = { r.left + S(3), r.top + S(3), r.right - S(3), r.bottom - S(3) };
    HBRUSH fb = CreateSolidBrush(fg);
    FrameRect(hdc, &f, fb);
    DeleteObject(fb);
  }
  if (drop) {
    // Drop-down arrow
    Gdiplus::Graphics g(hdc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::SolidBrush b(gcol(fg));
    float cx = (float)(r.right - S(18)), cy = (r.top + r.bottom) / 2.0f;
    float a = (float)S(4);
    Gdiplus::PointF pts[3] = { { cx - a, cy - a / 2 }, { cx + a, cy - a / 2 }, { cx, cy + a / 2 + 1 } };
    g.FillPolygon(&b, pts, 3);
  }
}

static LRESULT CALLBACK btn_subclass(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR)
{
  switch (msg) {
    case WM_MOUSEMOVE:
      if (g_hot_btn != (int)id) {
        g_hot_btn = (int)id;
        InvalidateRect(h, nullptr, FALSE);
        TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, h, 0 };
        TrackMouseEvent(&tme);
      }
      break;
    case WM_MOUSELEAVE:
      if (g_hot_btn == (int)id) {
        g_hot_btn = -1;
        InvalidateRect(h, nullptr, FALSE);
      }
      break;
  }
  return DefSubclassProc(h, msg, wp, lp);
}

// ---------------------------------------------------------------------------
// Drive list (owner drawn list box)

static void draw_list_item(const DRAWITEMSTRUCT * di)
{
  if ((int)di->itemID < 0 || (int)di->itemID >= (int)g_drives.size())
    return;
  const Drive & d = *g_drives[di->itemID];
  RECT r = di->rcItem;
  HDC hdc = di->hDC;
  bool sel = di->itemState & ODS_SELECTED;

  HBRUSH bg = CreateSolidBrush(C_BG);
  FillRect(hdc, &r, bg);
  DeleteObject(bg);

  RECT card = { r.left + S(2), r.top + S(3), r.right - S(4), r.bottom - S(3) };
  if (sel) {
    RECT outer = { card.left - S(2), card.top - S(2), card.right + S(2), card.bottom + S(2) };
    fill_round(hdc, outer, S(10), C_ACCENT);
  }
  fill_round(hdc, card, S(8), C_PANEL);
  // Health stripe
  RECT stripe = { card.left, card.top, card.left + S(7), card.bottom };
  fill_round(hdc, stripe, S(4), health_color(d.health));
  RECT cover = { card.left + S(4), card.top, card.left + S(8), card.bottom };
  HBRUSH pb = CreateSolidBrush(C_PANEL);
  FillRect(hdc, &cover, pb);
  DeleteObject(pb);

  // Health pill (top right)
  std::wstring hl = health_label(d.health);
  SIZE hs = text_size(hdc, hl, g_font_bold);
  RECT pill = { card.right - S(10) - hs.cx - S(16), card.top + S(10), card.right - S(10), card.top + S(10) + S(22) };
  fill_round(hdc, pill, S(11), health_tint(d.health));
  draw_text(hdc, hl, pill, g_font_bold, health_text_color(d.health), DT_CENTER | DT_VCENTER | DT_SINGLELINE);

  // Model
  RECT mr = { card.left + S(18), card.top + S(8), pill.left - S(8), card.top + S(34) };
  draw_text(hdc, d.model.empty() ? d.name() : d.model, mr, g_font_bold, C_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
  // Second line
  std::wstring l2 = d.name() + L" · " + d.type_label() + L" · " + fmt_capacity(d.capacity_bytes);
  if (d.temperature > 0)
    l2 += L" · " + fmt_int(d.temperature) + L" °C";
  RECT r2 = { card.left + S(18), card.top + S(34), card.right - S(10), card.top + S(54) };
  draw_text(hdc, l2, r2, g_font_small, C_TEXT2, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
  // Third line: life bar or drive letters
  RECT r3 = { card.left + S(18), card.top + S(56), card.right - S(10), card.bottom - S(8) };
  int life = life_left(d);
  if (d.selftest.running) {
    std::wstring t = fmt(tr(S_ST_RUNNING), d.selftest.percent_done >= 0 ? fmt_int(d.selftest.percent_done) : L"?");
    draw_text(hdc, t, r3, g_font_small, C_INFO, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
  }
  else if (life >= 0) {
    std::wstring t = fmt(tr(S_LIFE_LEFT), fmt_int(life));
    SIZE ts = text_size(hdc, t, g_font_small);
    draw_text(hdc, t, r3, g_font_small, C_TEXT2, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    int bx = r3.left + ts.cx + S(10), by = (r3.top + r3.bottom) / 2 - S(3);
    RECT bar = { bx, by, r3.right, by + S(6) };
    if (bar.right - bar.left > S(30)) {
      fill_round(hdc, bar, S(3), C_BORDER);
      RECT f = bar;
      f.right = bar.left + bar_fill(bar.right - bar.left, bar.bottom - bar.top, life);
      if (f.right > f.left + S(4))
        fill_round(hdc, f, S(3), life_bar_color(d, life));
    }
  }
  else {
    draw_text(hdc, d.letters, r3, g_font_small, C_TEXT2, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
  }
}

// Tooltip of the drive list: full model name (may be cut off in the list),
// type, capacity, device and rating of the item under the mouse
static std::wstring list_tooltip(int item)
{
  if (item < 0 || item >= (int)g_drives.size())
    return L"";
  const Drive & d = *g_drives[item];
  std::wstring t = d.model.empty() ? d.name() : d.model;
  t += L"\n" + d.type_label() + L" · " + fmt_capacity(d.capacity_bytes) + L" · " + d.name_letters();
  t += L"\n" + std::wstring(tr(S_FINDINGS)) + L": " + health_label(d.health);
  return t;
}

static LRESULT CALLBACK list_subclass(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR)
{
  if (msg == WM_MOUSEMOVE && g_tip) {
    LRESULT r = SendMessageW(h, LB_ITEMFROMPOINT, 0, lp);
    int item = HIWORD(r) ? -1 : (int)LOWORD(r);
    if (item != g_tip_item) {
      // Another item: hide the old text, the tooltip asks for the new one
      g_tip_item = item;
      SendMessageW(g_tip, TTM_POP, 0, 0);
      SendMessageW(g_tip, TTM_ACTIVATE, item >= 0, 0);
    }
  }
  else if (msg == WM_MOUSELEAVE)
    g_tip_item = -1;
  return DefSubclassProc(h, msg, wp, lp);
}

// ---------------------------------------------------------------------------
// Summary panel

static void paint_summary(HWND hwnd, HDC hdc)
{
  RECT rc;
  GetClientRect(hwnd, &rc);
  HBRUSH bg = CreateSolidBrush(C_BG);
  FillRect(hdc, &rc, bg);
  DeleteObject(bg);
  fill_round(hdc, rc, S(12), C_PANEL);

  const Drive * d = (g_sel >= 0 && g_sel < (int)g_drives.size()) ? g_drives[g_sel].get() : nullptr;
  if (!d) {
    draw_text(hdc, g_busy ? tr(S_READING) : tr(S_NO_DRIVE), rc, g_font_title, C_TEXT2, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    return;
  }
  int pad = S(18);
  int D = S(116);
  int cx = pad, cy = pad;
  COLORREF hc = health_color(d->health);
  int life = life_left(*d);

  // Health circle: ring with life percentage, health label inside
  fill_circle(hdc, cx, cy, D, health_tint(d->health));
  ring(hdc, cx, cy, D, S(10), C_RING, hc, life >= 0 ? life : (d->health == Health::Unknown ? 0 : 100));
  RECT lab = { cx, cy + D / 2 - S(26), cx + D, cy + D / 2 + S(4) };
  draw_text(hdc, health_label(d->health), lab, g_font_big, health_text_color(d->health), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
  if (life >= 0) {
    RECT lr = { cx, cy + D / 2 + S(4), cx + D, cy + D / 2 + S(26) };
    draw_text(hdc, fmt_int(life) + L" %", lr, g_font_bold, health_text_color(d->health), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
  }

  // Title and identification
  int x = cx + D + S(22), y = cy + S(2), right = rc.right - pad;
  RECT tr_ = { x, y, right, y + S(30) };
  draw_text(hdc, d->model.empty() ? d->name() : d->model, tr_, g_font_title, C_TEXT, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS);
  y += S(32);
  RECT sr = { x, y, right, y + S(20) };
  draw_text(hdc, d->type_label() + L"  ·  " + fmt_capacity(d->capacity_bytes) + L"  ·  " + d->interface_str, sr, g_font, C_TEXT2,
            DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS);
  y += S(28);
  struct { StrId k; std::wstring v; } kv[] = {
    { S_SERIAL, shown_serial(*d) }, { S_FIRMWARE, d->firmware },
    { S_DEVICE, d->name_letters() }, { S_FAMILY, d->family } };
  int colw = (right - x) / 2;
  for (int i = 0; i < 4; i++) {
    int kx = x + (i % 2) * colw, ky = y + (i / 2) * S(26);
    if (kv[i].v.empty())
      continue;
    std::wstring k = std::wstring(tr(kv[i].k)) + L":";
    SIZE ks = text_size(hdc, k, g_font_small);
    RECT kr = { kx, ky, kx + ks.cx + S(6), ky + S(22) };
    draw_text(hdc, k, kr, g_font_small, C_TEXT2, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    RECT vr = { kr.right, ky, kx + colw - S(8), ky + S(22) };
    draw_text(hdc, kv[i].v, vr, g_font_bold, C_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
  }

  // Tiles
  int ty = cy + D + S(16), th = S(64), gap = S(10);
  int tw = (rc.right - 2 * pad - 5 * gap) / 6;
  struct Tile { StrId label; std::wstring value; std::wstring sub; COLORREF color; int bar; };
  COLORREF tcol = C_TEXT;
  if (d->temperature > 0 && d->temp_warn > 0) {
    if (d->temperature >= d->temp_warn) tcol = health_text_color(Health::Bad);
    else if (d->temperature >= d->temp_warn - 10) tcol = health_text_color(Health::Caution);
  }
  std::wstring years;
  if (d->power_on_hours >= 0)
    years = fmt(tr(S_YEARS), fmt_dec(d->power_on_hours / 8766.0, 1));
  Tile tiles[6] = {
    { S_T_TEMP, d->temperature > 0 ? fmt_int(d->temperature) + L" °C" : tr(S_NA), L"", tcol, -1 },
    { S_T_HOURS, d->power_on_hours >= 0 ? fmt_int(d->power_on_hours) + L" h" : tr(S_NA), years, C_TEXT, -1 },
    { S_T_CYCLES, d->power_cycles >= 0 ? fmt_int(d->power_cycles) : tr(S_NA), L"", C_TEXT, -1 },
    { S_T_WRITTEN, fmt_bytes(d->bytes_written), L"", C_TEXT, -1 },
    { S_T_READ, fmt_bytes(d->bytes_read), L"", C_TEXT, -1 },
    { life >= 0 ? S_T_LIFE : S_T_SPARE, life >= 0 ? fmt_int(life) + L" %" : (d->spare >= 0 ? fmt_int(d->spare) + L" %" : tr(S_NA)), L"",
      C_TEXT, life },
  };
  for (int i = 0; i < 6; i++) {
    RECT t = { pad + i * (tw + gap), ty, pad + i * (tw + gap) + tw, ty + th };
    fill_round(hdc, t, S(10), C_TILE);
    RECT l = { t.left + S(12), t.top + S(7), t.right - S(8), t.top + S(25) };
    draw_text(hdc, tr(tiles[i].label), l, g_font_small, C_TEXT2, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS);
    RECT v = { t.left + S(12), t.top + S(24), t.right - S(8), t.top + S(48) };
    draw_text(hdc, tiles[i].value, v, g_font_tile, tiles[i].color, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (!tiles[i].sub.empty()) {
      RECT s = { t.left + S(12), t.top + S(46), t.right - S(8), t.bottom - S(2) };
      draw_text(hdc, tiles[i].sub, s, g_font_small, C_TEXT2, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
    if (tiles[i].bar >= 0) {
      RECT b = { t.left + S(12), t.bottom - S(12), t.right - S(12), t.bottom - S(7) };
      fill_round(hdc, b, S(2), C_BORDER);
      RECT f = b;
      f.right = b.left + bar_fill(b.right - b.left, b.bottom - b.top, tiles[i].bar);
      if (f.right > f.left + S(3))
        fill_round(hdc, f, S(2), life_bar_color(*d, tiles[i].bar));
    }
  }

  // Findings
  int fy = ty + th + S(14);
  RECT fh = { pad, fy, right, fy + S(22) };
  draw_text(hdc, tr(S_FINDINGS), fh, g_font_bold, C_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
  fy += S(24);
  if (d->findings.empty()) {
    fill_circle(hdc, pad, fy + S(3), S(16), health_color(Health::Good));
    {
      // Check mark
      Gdiplus::Graphics g(hdc);
      g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
      Gdiplus::Pen pen(Gdiplus::Color(255, 255, 255, 255), (float)S(2));
      pen.SetStartCap(Gdiplus::LineCapRound);
      pen.SetEndCap(Gdiplus::LineCapRound);
      pen.SetLineJoin(Gdiplus::LineJoinRound);
      float x0 = (float)pad, y0 = (float)(fy + S(3));
      Gdiplus::PointF pts[3] = { { x0 + S(4.5f), y0 + S(8.5f) }, { x0 + S(7), y0 + S(11) }, { x0 + S(11.5f), y0 + S(5.5f) } };
      g.DrawLines(&pen, pts, 3);
    }
    RECT t = { pad + S(24), fy, right, fy + S(22) };
    draw_text(hdc, tr(S_NO_FINDINGS), t, g_font, C_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    fy += S(22);
  }
  else {
    int shown = 0;
    for (const auto & f : d->findings) {
      if (shown++ >= 6)
        break;
      COLORREF dc = f.level == Health::Good ? C_INFO : health_color(f.level);
      fill_circle(hdc, pad + S(3), fy + S(7), S(9), dc);
      RECT t = { pad + S(24), fy, right, fy + S(22) };
      draw_text(hdc, f.text, t, g_font, f.level == Health::Bad ? health_text_color(Health::Bad) : C_TEXT,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
      fy += S(22);
    }
  }

  // Running self-test
  if (d->selftest.running) {
    fy += S(6);
    int pct = d->selftest.percent_done;
    std::wstring t = fmt(tr(S_ST_RUNNING), pct >= 0 ? fmt_int(pct) : L"?");
    RECT tr2 = { pad, fy, pad + S(300), fy + S(20) };
    draw_text(hdc, t, tr2, g_font_bold, C_INFO, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    RECT b = { pad + S(310), fy + S(6), right, fy + S(14) };
    fill_round(hdc, b, S(4), C_BORDER);
    if (pct > 0) {
      RECT f = b;
      f.right = b.left + (b.right - b.left) * pct / 100;
      fill_round(hdc, f, S(4), C_INFO);
    }
  }
}

static LRESULT CALLBACK summary_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
  switch (msg) {
    case WM_PAINT: {
      PAINTSTRUCT ps;
      HDC hdc = BeginPaint(hwnd, &ps);
      RECT rc;
      GetClientRect(hwnd, &rc);
      HDC mem = CreateCompatibleDC(hdc);
      HBITMAP bmp = CreateCompatibleBitmap(hdc, max(1, (int)rc.right), max(1, (int)rc.bottom));
      HGDIOBJ old = SelectObject(mem, bmp);
      paint_summary(hwnd, mem);
      BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
      SelectObject(mem, old);
      DeleteObject(bmp);
      DeleteDC(mem);
      EndPaint(hwnd, &ps);
      return 0;
    }
    case WM_ERASEBKGND:
      return 1;
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}


// ---------------------------------------------------------------------------
// Progress bar: determinate when total > 0, otherwise a moving segment

static void draw_progress(HDC hdc, const RECT & r, int done, int total, COLORREF track, COLORREF fill)
{
  int w = r.right - r.left, h = r.bottom - r.top;
  if (w <= 0 || h <= 0)
    return;
  fill_round(hdc, r, h / 2, track);
  if (total > 0) {
    // Show progress already while a drive is being read (half a step)
    int fw = (int)((w * (2LL * done + (done < total ? 1 : 0))) / (2LL * total));
    fw = std::max(fw, h);
    RECT f = { r.left, r.top, r.left + std::min(fw, w), r.bottom };
    fill_round(hdc, f, h / 2, fill);
    // Moving highlight in the filled part
    int hw = std::max(h * 3, w / 6);
    int span = f.right - f.left + hw;
    int x = f.left - hw + (g_anim * S(6)) % std::max(1, span);
    Gdiplus::Graphics g(hdc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::Region clip(Gdiplus::Rect(f.left, f.top, f.right - f.left, h));
    g.SetClip(&clip);
    Gdiplus::LinearGradientBrush lb(Gdiplus::Point(x, 0), Gdiplus::Point(x + hw, 0),
                                   Gdiplus::Color(0, 255, 255, 255), Gdiplus::Color(0, 255, 255, 255));
    Gdiplus::Color cols[3] = { Gdiplus::Color(0, 255, 255, 255), Gdiplus::Color(110, 255, 255, 255), Gdiplus::Color(0, 255, 255, 255) };
    Gdiplus::REAL pos[3] = { 0.0f, 0.5f, 1.0f };
    lb.SetInterpolationColors(cols, pos, 3);
    g.FillRectangle(&lb, x, f.top, hw, h);
  }
  else {
    int sw = std::max(w / 4, h * 2);
    int span = w + sw;
    int x = r.left - sw + (g_anim * S(5)) % span;
    RECT f = { std::max(x, (int)r.left), r.top, std::min(x + sw, (int)r.right), r.bottom };
    if (f.right - f.left > 2)
      fill_round(hdc, f, h / 2, fill);
  }
}

// ---------------------------------------------------------------------------
// Start dialog: shown until the drives have been read

static const int SPLASH_W = 440, SPLASH_H = 210;

static void paint_splash(HWND hwnd, HDC hdc)
{
  RECT rc;
  GetClientRect(hwnd, &rc);
  HBRUSH bg = CreateSolidBrush(C_PANEL);
  FillRect(hdc, &rc, bg);
  DeleteObject(bg);
  // Dark top band like the main window header
  RECT top = { 0, 0, rc.right, S(84) };
  HBRUSH hb = CreateSolidBrush(C_HEADER);
  FillRect(hdc, &top, hb);
  DeleteObject(hb);
  int ls = S(44), lx = S(24), ly = (S(84) - ls) / 2;
  draw_app_icon(hdc, lx, ly, ls);
  RECT tr_ = { lx + ls + S(14), 0, rc.right - S(16), S(84) / 2 + S(8) };
  draw_text(hdc, L"DriveToolbox", tr_, g_font_header, RGB(255, 255, 255), DT_LEFT | DT_BOTTOM | DT_SINGLELINE);
  RECT sr = { lx + ls + S(14), S(84) / 2 + S(8), rc.right - S(16), S(84) };
  draw_text(hdc, std::wstring(L"FixSomeBits · v") + APP_VERSION_W, sr, g_font_small, RGB(0x94, 0xA3, 0xB8), DT_LEFT | DT_TOP | DT_SINGLELINE);

  std::wstring line1, line2;
  if (g_prog_total == 0)
    line1 = tr(S_STAT_SCAN);
  else if (g_prog_phase == 1) {
    line1 = fmt(tr(S_SPLASH_READ), fmt_int(std::min(g_prog_done + 1, g_prog_total)), fmt_int(g_prog_total));
    line2 = g_prog_name;
  }
  else
    line1 = fmt(tr(S_STAT_DETAILS), fmt_int(std::min(g_prog_done + 1, g_prog_total)), fmt_int(g_prog_total));
  RECT t1 = { S(24), S(102), rc.right - S(24), S(126) };
  draw_text(hdc, line1, t1, g_font_bold, C_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
  RECT t2 = { S(24), S(126), rc.right - S(24), S(148) };
  draw_text(hdc, line2, t2, g_font_small, C_TEXT2, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
  RECT bar = { S(24), S(162), rc.right - S(24), S(172) };
  draw_progress(hdc, bar, g_prog_done, g_prog_phase == 1 ? g_prog_total : 0, C_BORDER, C_ACCENT);
  // Thin border
  HBRUSH br = CreateSolidBrush(C_TRACK);
  FrameRect(hdc, &rc, br);
  DeleteObject(br);
}

static LRESULT CALLBACK splash_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
  switch (msg) {
    case WM_PAINT: {
      PAINTSTRUCT ps;
      HDC hdc = BeginPaint(hwnd, &ps);
      RECT rc;
      GetClientRect(hwnd, &rc);
      HDC mem = CreateCompatibleDC(hdc);
      HBITMAP bmp = CreateCompatibleBitmap(hdc, std::max(1, (int)rc.right), std::max(1, (int)rc.bottom));
      HGDIOBJ old = SelectObject(mem, bmp);
      paint_splash(hwnd, mem);
      BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
      SelectObject(mem, old);
      DeleteObject(bmp);
      DeleteDC(mem);
      EndPaint(hwnd, &ps);
      return 0;
    }
    case WM_ERASEBKGND:
      return 1;
    case WM_NCHITTEST: {
      // Allow moving the dialog with the mouse
      LRESULT h = DefWindowProcW(hwnd, msg, wp, lp);
      return h == HTCLIENT ? HTCAPTION : h;
    }
    case WM_CLOSE:
      // Closing the start dialog ends the program
      PostMessageW(g_hwnd, WM_CLOSE, 0, 0);
      return 0;
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}

static HWND create_splash(HINSTANCE inst)
{
  int w = S(SPLASH_W), h = S(SPLASH_H);
  RECT wa;
  SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
  HWND sp = CreateWindowExW(WS_EX_APPWINDOW, L"DTBSplash", L"FixSomeBits DriveToolbox", WS_POPUP,
                            wa.left + (wa.right - wa.left - w) / 2, wa.top + (wa.bottom - wa.top - h) / 2, w, h,
                            nullptr, nullptr, inst, nullptr);
  HRGN rgn = CreateRoundRectRgn(0, 0, w + 1, h + 1, S(16), S(16));
  SetWindowRgn(sp, rgn, FALSE);
  ShowWindow(sp, SW_SHOWNORMAL);
  UpdateWindow(sp);
  return sp;
}

// ---------------------------------------------------------------------------
// Main window

// ---------------------------------------------------------------------------
// Dark mode. What Windows does not offer for a control is drawn here

static bool system_dark()
{
  HIGHCONTRASTW hc = { sizeof(hc), 0, nullptr };
  if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0) && (hc.dwFlags & HCF_HIGHCONTRASTON))
    return false;
  DWORD v = 1, sz = sizeof(v);
  RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme",
               RRF_RT_REG_DWORD, nullptr, &v, &sz);
  return v == 0;
}

static void dark_title(HWND h)
{
  BOOL on = g_dark;
  if (FAILED(DwmSetWindowAttribute(h, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &on, sizeof(on))))
    DwmSetWindowAttribute(h, 19 /* the same before Windows 10 20H1 */, &on, sizeof(on));
}

// Dark popup menus. Windows has no documented function for that; without it the menus just stay light
static void dark_menus()
{
  static HMODULE ux = LoadLibraryExW(L"uxtheme.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
  typedef LONG (WINAPI * GetVersionFn)(OSVERSIONINFOW *);
  static auto version = (GetVersionFn)(void *)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion");
  OSVERSIONINFOW v = {};
  v.dwOSVersionInfoSize = sizeof(v);
  if (!ux || !version || version(&v) || v.dwBuildNumber < 18362)      // Windows 10 1903
    return;
  static auto mode = (int (WINAPI *)(int))(void *)GetProcAddress(ux, MAKEINTRESOURCEA(135));    // SetPreferredAppMode
  static auto flush = (void (WINAPI *)())(void *)GetProcAddress(ux, MAKEINTRESOURCEA(136));     // FlushMenuThemes
  if (mode && flush) {
    mode(g_dark ? 2 : 3);                       // ForceDark, ForceLight
    flush();
  }
}

// Table header: the parts of Windows have dark text even on a dark background
static LRESULT CALLBACK lv_subclass(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR)
{
  if (msg == WM_NOTIFY && g_dark && ((NMHDR *)lp)->code == NM_CUSTOMDRAW && ((NMHDR *)lp)->hwndFrom == ListView_GetHeader(h)) {
    NMCUSTOMDRAW * cd = (NMCUSTOMDRAW *)lp;
    HWND hd = cd->hdr.hwndFrom;
    HBRUSH bg = CreateSolidBrush(C_TILE), line = CreateSolidBrush(C_BORDER);
    LRESULT res = CDRF_DODEFAULT;
    if (cd->dwDrawStage == CDDS_PREPAINT)
      res = CDRF_NOTIFYITEMDRAW | CDRF_NOTIFYPOSTPAINT;
    else if (cd->dwDrawStage == CDDS_ITEMPREPAINT) {
      RECT r = cd->rc;
      FillRect(cd->hdc, &r, bg);
      RECT s = { r.right - 1, r.top + S(4), r.right, r.bottom - S(4) };
      FillRect(cd->hdc, &s, line);
      wchar_t t[128] = L"";
      HDITEMW it = {};
      it.mask = HDI_TEXT | HDI_FORMAT;
      it.pszText = t;
      it.cchTextMax = 128;
      Header_GetItem(hd, (int)cd->dwItemSpec, &it);
      r.left += S(6);
      r.right -= S(6);
      draw_text(cd->hdc, t, r, g_font, C_TEXT, ((it.fmt & HDF_JUSTIFYMASK) == HDF_RIGHT ? DT_RIGHT : DT_LEFT) | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
      res = CDRF_SKIPDEFAULT;
    }
    else if (cd->dwDrawStage == CDDS_POSTPAINT) {
      RECT all, last = {};                      // right of the last column
      GetClientRect(hd, &all);
      const int n = Header_GetItemCount(hd);
      if (n > 0)
        Header_GetItemRect(hd, n - 1, &last);
      all.left = last.right;
      if (all.right > all.left)
        FillRect(cd->hdc, &all, bg);
    }
    DeleteObject(bg);
    DeleteObject(line);
    return res;
  }
  return DefSubclassProc(h, msg, wp, lp);
}

// Tabs: Windows has no dark ones
static LRESULT CALLBACK tab_subclass(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR)
{
  if (!g_dark)
    return DefSubclassProc(h, msg, wp, lp);
  if (msg == WM_ERASEBKGND)
    return 1;
  if (msg == WM_SETFOCUS || msg == WM_KILLFOCUS || msg == WM_UPDATEUISTATE) {
    LRESULT r = DefSubclassProc(h, msg, wp, lp);
    InvalidateRect(h, nullptr, FALSE);
    return r;
  }
  if (msg != WM_PAINT)
    return DefSubclassProc(h, msg, wp, lp);
  PAINTSTRUCT ps;
  HDC hdc = BeginPaint(h, &ps);
  RECT rc, body;
  GetClientRect(h, &rc);
  HBRUSH bg = CreateSolidBrush(C_BG), panel = CreateSolidBrush(C_PANEL), tile = CreateSolidBrush(C_TILE), line = CreateSolidBrush(C_BORDER),
         accent = CreateSolidBrush(C_ACCENT);
  FillRect(hdc, &rc, bg);
  body = rc;
  RECT first;
  if (TabCtrl_GetItemRect(h, 0, &first))
    body.top = first.bottom;
  FillRect(hdc, &body, panel);
  FrameRect(hdc, &body, line);
  const int sel = TabCtrl_GetCurSel(h);
  for (int i = 0; i < TabCtrl_GetItemCount(h); i++) {
    RECT r;
    if (!TabCtrl_GetItemRect(h, i, &r))
      continue;
    wchar_t t[128] = L"";
    TCITEMW it = {};
    it.mask = TCIF_TEXT;
    it.pszText = t;
    it.cchTextMax = 128;
    TabCtrl_GetItem(h, i, &it);
    RECT edge = r;
    edge.bottom += 1;
    FillRect(hdc, &edge, line);
    RECT in = { r.left + 1, r.top + 1, r.right - 1, i == sel ? r.bottom + 1 : r.bottom };
    FillRect(hdc, &in, i == sel ? panel : tile);
    if (i == sel) {
      RECT a = { r.left, r.top, r.right, r.top + S(2) };
      FillRect(hdc, &a, accent);
    }
    draw_text(hdc, t, r, g_font, i == sel ? C_TEXT : C_TEXT2, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    if (i == sel && GetFocus() == h && !(SendMessageW(h, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS)) {
      RECT f = { r.left + S(3), r.top + S(4), r.right - S(3), r.bottom - S(2) };
      SetTextColor(hdc, C_TEXT);
      SetBkColor(hdc, C_PANEL);
      DrawFocusRect(hdc, &f);
    }
  }
  for (HBRUSH b : { bg, panel, tile, line, accent })
    DeleteObject(b);
  EndPaint(h, &ps);
  return 0;
}

static void apply_theme()
{
  set_palette(g_theme == TH_DARK || (g_theme == TH_AUTO && system_dark()));
  for (HBRUSH * b : { &g_br_bg, &g_br_panel })
    if (*b)
      DeleteObject(*b);
  g_br_bg = CreateSolidBrush(C_BG);
  g_br_panel = CreateSolidBrush(C_PANEL);
  dark_menus();
  dark_title(g_hwnd);
  const wchar_t * theme = g_dark ? L"DarkMode_Explorer" : L"Explorer";
  for (HWND lv : g_lv) {
    SetWindowTheme(lv, theme, nullptr);
    ListView_SetBkColor(lv, g_dark ? C_PANEL : GetSysColor(COLOR_WINDOW));
    ListView_SetTextBkColor(lv, g_dark ? C_PANEL : GetSysColor(COLOR_WINDOW));
    ListView_SetTextColor(lv, g_dark ? C_TEXT : GetSysColor(COLOR_WINDOWTEXT));
  }
  SetWindowTheme(g_list, theme, nullptr);
  SetWindowTheme(g_raw, theme, nullptr);
  SetWindowLongPtrW(g_raw, GWL_EXSTYLE, g_dark ? 0 : WS_EX_CLIENTEDGE);
  SetWindowPos(g_raw, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
  SetWindowTheme(g_tip, theme, nullptr);
  for (HWND b : g_st_btn)
    SetWindowTheme(b, theme, nullptr);
  // The bar has its own colours only without a theme
  SetWindowTheme(g_st_progress, g_dark ? L"" : nullptr, g_dark ? L"" : nullptr);
  SendMessageW(g_st_progress, PBM_SETBARCOLOR, 0, g_dark ? C_INFO : CLR_DEFAULT);
  SendMessageW(g_st_progress, PBM_SETBKCOLOR, 0, g_dark ? C_BORDER : CLR_DEFAULT);
  find_tab_color();
}

// The Tab key leaves the raw output instead of being swallowed, and its text is not marked then
static LRESULT CALLBACK raw_subclass(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR)
{
  const LRESULT r = DefSubclassProc(h, msg, wp, lp);
  return msg == WM_GETDLGCODE ? r & ~(LRESULT)(DLGC_WANTALLKEYS | DLGC_WANTTAB | DLGC_HASSETSEL) : r;
}

static HWND make_lv(HWND parent, int id)
{
  HWND lv = CreateWindowExW(0, WC_LISTVIEWW, L"", WS_CHILD | WS_TABSTOP | WS_CLIPSIBLINGS | LVS_REPORT | LVS_SHOWSELALWAYS | LVS_SINGLESEL,
                            0, 0, 10, 10, parent, (HMENU)(INT_PTR)id, g_inst, nullptr);
  ListView_SetExtendedListViewStyle(lv, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
  SetWindowSubclass(lv, lv_subclass, 0, 0);
  return lv;
}

static void set_fonts()
{
  for (HWND lv : g_lv) SendMessageW(lv, WM_SETFONT, (WPARAM)g_font, TRUE);
  SendMessageW(g_tab, WM_SETFONT, (WPARAM)g_font, TRUE);
  SendMessageW(g_raw, WM_SETFONT, (WPARAM)g_font_mono, TRUE);
  for (HWND b : g_st_btn) SendMessageW(b, WM_SETFONT, (WPARAM)g_font, TRUE);
  SendMessageW(g_st_label, WM_SETFONT, (WPARAM)g_font, TRUE);
  SendMessageW(g_list, LB_SETITEMHEIGHT, 0, S(84));
}

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
  switch (msg) {
    case WM_CREATE: {
      g_hwnd = hwnd;
      g_dpi = g_demo_dpi > 0 ? g_demo_dpi : (int)GetDpiForWindow(hwnd);
      create_fonts();
      for (int i = 0; i < NUM_BTN; i++) {
        g_btn[i] = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, 0, 0, 10, 10, hwnd,
                                   (HMENU)(INT_PTR)(IDC_BTN_REFRESH + i), g_inst, nullptr);
        SetWindowSubclass(g_btn[i], btn_subclass, i, 0);
      }
      g_list = CreateWindowExW(0, L"LISTBOX", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | LBS_OWNERDRAWFIXED | LBS_NOTIFY |
                               LBS_NOINTEGRALHEIGHT, 0, 0, 10, 10, hwnd, (HMENU)IDC_LIST, g_inst, nullptr);
      SetWindowSubclass(g_list, list_subclass, 0, 0);
      g_tip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP,
                              CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, hwnd, nullptr, g_inst, nullptr);
      {
        TTTOOLINFOW ti = {};
        ti.cbSize = sizeof(ti);
        ti.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
        ti.hwnd = hwnd;
        ti.uId = (UINT_PTR)g_list;
        ti.lpszText = LPSTR_TEXTCALLBACKW;
        SendMessageW(g_tip, TTM_ADDTOOLW, 0, (LPARAM)&ti);
        SendMessageW(g_tip, TTM_SETMAXTIPWIDTH, 0, 600);   // allows line breaks
        SendMessageW(g_tip, TTM_SETDELAYTIME, TTDT_AUTOPOP, 15000);
      }
      g_summary = CreateWindowExW(0, L"DTBSummary", L"", WS_CHILD | WS_VISIBLE, 0, 0, 10, 10, hwnd, (HMENU)IDC_SUMMARY, g_inst, nullptr);
      g_tab = CreateWindowExW(0, WC_TABCONTROLW, L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPSIBLINGS, 0, 0, 10, 10, hwnd, (HMENU)IDC_TAB, g_inst, nullptr);
      for (int i = 0; i < 5; i++) {
        TCITEMW ti = {};
        ti.mask = TCIF_TEXT;
        ti.pszText = (LPWSTR)L"";
        TabCtrl_InsertItem(g_tab, i, &ti);
      }
      for (int i = 0; i < 4; i++)
        g_lv[i] = make_lv(hwnd, IDC_LV_ATTR + i);
      g_raw = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_TABSTOP | WS_CLIPSIBLINGS | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE | ES_READONLY |
                              ES_AUTOHSCROLL | ES_AUTOVSCROLL, 0, 0, 10, 10, hwnd, (HMENU)IDC_RAW, g_inst, nullptr);
      SendMessageW(g_raw, EM_SETLIMITTEXT, 0, 0);
      SetWindowSubclass(g_raw, raw_subclass, 0, 0);
      for (int i = 0; i < 3; i++)
        g_st_btn[i] = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_CLIPSIBLINGS | WS_TABSTOP | BS_PUSHBUTTON, 0, 0, 10, 10, hwnd,
                                      (HMENU)(INT_PTR)(IDC_ST_SHORT + i), g_inst, nullptr);
      g_st_label = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_CLIPSIBLINGS | SS_LEFT | SS_ENDELLIPSIS, 0, 0, 10, 10, hwnd, (HMENU)IDC_ST_LABEL, g_inst, nullptr);
      g_st_progress = CreateWindowExW(0, PROGRESS_CLASSW, L"", WS_CHILD | WS_CLIPSIBLINGS, 0, 0, 10, 10, hwnd, (HMENU)IDC_ST_PROGRESS, g_inst, nullptr);
      SetWindowSubclass(g_tab, tab_subclass, 0, 0);
      apply_theme();
      // Z order: tab control below its pages
      SetWindowPos(g_tab, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
      set_fonts();
      apply_texts();
      show_tab(0);
      return 0;
    }
    case WM_SETTINGCHANGE:
      // Windows sends this several times
      if (g_theme == TH_AUTO && lp && !wcscmp((LPCWSTR)lp, L"ImmersiveColorSet") && system_dark() != g_dark) {
        apply_theme();
        layout();
        show_selection(true);
      }
      break;
    case WM_SYSCOLORCHANGE:
      apply_theme();
      layout();
      show_selection(true);
      return 0;
    case WM_THEMECHANGED:
      find_tab_color();
      layout();
      return 0;
    case WM_SIZE:
      layout();
      return 0;
    case WM_GETMINMAXINFO: {
      MINMAXINFO * mm = (MINMAXINFO *)lp;
      mm->ptMinTrackSize.x = S(980);
      mm->ptMinTrackSize.y = S(640);
      return 0;
    }
    case WM_DPICHANGED: {
      g_dpi = HIWORD(wp);
      create_fonts();
      set_fonts();
      RECT * r = (RECT *)lp;
      SetWindowPos(hwnd, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
      show_selection();
      layout();
      return 0;
    }
    case WM_ERASEBKGND:
      return 1;
    case WM_PAINT: {
      PAINTSTRUCT ps;
      HDC hdc = BeginPaint(hwnd, &ps);
      RECT rc;
      GetClientRect(hwnd, &rc);
      HDC mem = CreateCompatibleDC(hdc);
      HBITMAP bmp = CreateCompatibleBitmap(hdc, max(1, (int)rc.right), max(1, (int)rc.bottom));
      HGDIOBJ old = SelectObject(mem, bmp);
      paint_main(mem, rc);
      BitBlt(hdc, ps.rcPaint.left, ps.rcPaint.top, ps.rcPaint.right - ps.rcPaint.left, ps.rcPaint.bottom - ps.rcPaint.top,
             mem, ps.rcPaint.left, ps.rcPaint.top, SRCCOPY);
      SelectObject(mem, old);
      DeleteObject(bmp);
      DeleteDC(mem);
      EndPaint(hwnd, &ps);
      return 0;
    }
    case WM_CTLCOLORLISTBOX:
      return (LRESULT)g_br_bg;
    case WM_CTLCOLORBTN:
      if (g_dark)
        return (LRESULT)g_br_tab;                // corners of the buttons
      break;
    case WM_CTLCOLORSTATIC: {
      HDC dc = (HDC)wp;
      SetBkColor(dc, g_dark ? C_PANEL : GetSysColor(COLOR_WINDOW));
      SetTextColor(dc, g_dark ? C_TEXT : GetSysColor(COLOR_WINDOWTEXT));
      if ((HWND)lp == g_st_label) {
        SetBkColor(dc, g_tab_color);
        return (LRESULT)g_br_tab;
      }
      return (LRESULT)(g_dark ? g_br_panel : GetSysColorBrush(COLOR_WINDOW));
    }
    case WM_MEASUREITEM: {
      MEASUREITEMSTRUCT * mi = (MEASUREITEMSTRUCT *)lp;
      if (mi->CtlID == IDC_LIST)
        mi->itemHeight = S(84);
      return TRUE;
    }
    case WM_DRAWITEM: {
      const DRAWITEMSTRUCT * di = (const DRAWITEMSTRUCT *)lp;
      if (di->CtlID == IDC_LIST)
        draw_list_item(di);
      else if (di->CtlID >= IDC_BTN_REFRESH && di->CtlID <= IDC_BTN_ABOUT)
        draw_header_button(di);
      return TRUE;
    }
    case WM_NOTIFY: {
      if (((NMHDR *)lp)->hwndFrom == g_tip && ((NMHDR *)lp)->code == TTN_GETDISPINFOW) {
        static std::wstring tip_text;
        NMTTDISPINFOW * di = (NMTTDISPINFOW *)lp;
        POINT pt;
        GetCursorPos(&pt);
        ScreenToClient(g_list, &pt);
        LRESULT r = SendMessageW(g_list, LB_ITEMFROMPOINT, 0, MAKELPARAM(pt.x, pt.y));
        g_tip_item = HIWORD(r) ? -1 : (int)LOWORD(r);
        tip_text = list_tooltip(g_tip_item);
        di->lpszText = (LPWSTR)tip_text.c_str();
        return 0;
      }
      NMHDR * n = (NMHDR *)lp;
      if (n->idFrom == IDC_TAB && n->code == TCN_SELCHANGE) {
        show_tab(TabCtrl_GetCurSel(g_tab));
        return 0;
      }
      if (n->code == NM_CUSTOMDRAW && n->idFrom >= IDC_LV_ATTR && n->idFrom <= IDC_LV_DET) {
        NMLVCUSTOMDRAW * cd = (NMLVCUSTOMDRAW *)lp;
        if (cd->nmcd.dwDrawStage == CDDS_PREPAINT)
          return CDRF_NOTIFYITEMDRAW;
        if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
          int flag = (int)cd->nmcd.lItemlParam;
          if (flag == 2) { cd->clrTextBk = health_tint(Health::Bad); cd->clrText = health_text_color(Health::Bad); }
          else if (flag == 1) { cd->clrTextBk = health_tint(Health::Caution); cd->clrText = health_text_color(Health::Caution); }
          return CDRF_DODEFAULT;
        }
      }
      break;
    }
    case WM_COMMAND: {
      int id = LOWORD(wp);
      if (id == IDC_LIST && HIWORD(wp) == LBN_SELCHANGE) {
        g_sel = (int)SendMessageW(g_list, LB_GETCURSEL, 0, 0);
        layout();
        show_selection();
        return 0;
      }
      switch (id) {
        case IDC_BTN_REFRESH: refresh(); break;
        case IDC_BTN_SAVE: popup_menu(1); break;
        case IDC_BTN_OPTIONS: popup_menu(2); break;
        case IDC_BTN_LANG: popup_menu(3); break;
        case IDC_BTN_ABOUT: popup_menu(4); break;
        case IDM_SAVE_IMAGE: save_image(); break;
        case IDM_OP_SOUND:
          g_sound = !g_sound;
          save_setting_dword(L"Sound", g_sound);
          if (g_sound)
            MessageBeep(MB_ICONWARNING);         // this is what it sounds like
          break;
        case IDM_OP_EVENTLOG: toggle_eventlog(); break;
        case IDM_OP_POWER: power_dialog(); break;
        case IDM_OP_HIDE:
          g_hide_serials = !g_hide_serials;
          save_setting_dword(L"HideSerials", g_hide_serials);
          show_selection(true);
          break;
        case IDM_DB_UPDATE: ask_db_update(); break;
        case IDM_ABOUT: DialogBoxParamW(g_inst, MAKEINTRESOURCEW(IDD_ABOUT), hwnd, about_proc, 0); break;
        case IDM_SAVE_HTML: do_export(ExportFormat::Html); break;
        case IDM_SAVE_TEXT: do_export(ExportFormat::Text); break;
        case IDM_SAVE_JSON: do_export(ExportFormat::Json); break;
        case IDM_SAVE_CSV:  do_export(ExportFormat::Csv); break;
        case IDC_ST_SHORT: start_selftest(0); break;
        case IDC_ST_LONG:  start_selftest(1); break;
        case IDC_ST_ABORT: start_selftest(2); break;
        default:
          if (id >= IDM_OP_AUTO_FIRST && id < IDM_OP_AUTO_FIRST + (int)std::size(AUTO_MINUTES)) {
            g_auto_min = AUTO_MINUTES[id - IDM_OP_AUTO_FIRST];
            save_setting_dword(L"AutoRefresh", (DWORD)g_auto_min);
            arm_auto_refresh();
          }
          else if (id >= IDM_OP_THEME_FIRST && id <= IDM_OP_THEME_FIRST + TH_DARK) {
            g_theme = id - IDM_OP_THEME_FIRST;
            save_setting_dword(L"Theme", (DWORD)g_theme);
            apply_theme();
            layout();
            show_selection(true);
          }
          else if (id == IDM_LANG_AUTO || (id >= IDM_LANG_FIRST && id < IDM_LANG_FIRST + L_COUNT)) {
            int l = id == IDM_LANG_AUTO ? -1 : id - IDM_LANG_FIRST;
            set_language(l);
            save_setting_dword(L"Language", (DWORD)l);
            apply_texts();
            status_found();
          }
      }
      return 0;
    }
    case WM_APP_PROGRESS: {
      std::unique_ptr<Progress> p((Progress *)lp);
      if ((int)wp != g_generation)
        return 0;
      g_prog_done = p->done;
      g_prog_total = p->total;
      g_prog_phase = p->phase;
      if (!p->name.empty())
        g_prog_name = p->name;
      if (p->total == 0)
        set_status(tr(S_STAT_SCAN));
      else if (p->phase == 1)
        set_status(fmt(tr(S_STAT_READ), std::vector<std::wstring>{ fmt_int(std::min(p->done + 1, p->total)), fmt_int(p->total), g_prog_name }));
      else if (g_pending_export < 0)
        set_status(fmt(tr(S_STAT_DETAILS), fmt_int(std::min(p->done + 1, p->total)), fmt_int(p->total)));
      if (g_splash)
        InvalidateRect(g_splash, nullptr, FALSE);
      return 0;
    }
    case WM_APP_PHASE1: {
      std::unique_ptr<DriveList> list((DriveList *)lp);
      if ((int)wp != g_generation)
        return 0;
      // Remember the selected drive to select it again after a refresh
      std::string sel_dev = (g_sel >= 0 && g_sel < (int)g_drives.size()) ? g_drives[g_sel]->id : "";
      // The state of a self-test is newer than the data that has just been read
      std::map<std::pair<std::string, std::wstring>, SelfTestState> tests;
      for (auto & d : g_drives)
        if (d->selftest.active())
          tests[{ d->id, d->serial }] = d->selftest;
      DriveList last = std::move(g_drives);
      g_drives.clear();
      bool worse = false;
      if (!g_automatic)
        g_twins.clear();
      std::map<std::wstring, bool> serials;     // value: found on the second way (CSMI, NVMe miniport, RAID controller)
      for (auto & d : *list) {
        if (d)
          g_twins.erase(d->id);                  // has been read, so this is decided anew below
        auto o = std::find_if(last.begin(), last.end(), [&](const auto & l) {
          return d && l && l->id == d->id && (d->asleep || l->serial == d->serial); });
        if (o != last.end()) {
          if (d->asleep) {                       // the old values stay
            d = std::move(*o);
            d->asleep = true;
          }
          else {
            if (d->read_ok && d->text.empty())   // until the new text is there
              d->text = (*o)->text;
          }
        }
        if (d && !d->asleep && g_read_lang != current_language())
          analyze_drive(*d);                     // texts in the language chosen meanwhile
        if (!d || (g_demo_dir.empty() && is_card_reader_slot(*d)) || is_optical_drive(*d))
          continue;
        // The same drive may be reported twice: /dev/sda and /dev/csmi0,0 or /dev/nvme0. In all other cases these are two
        // drives, even with the same serial number: some USB adapters have the same one for everybody
        if (!d->serial.empty()) {
          const bool csmi = d->dev_name.find("csmi") != std::string::npos || d->dev_name.find("nvme") != std::string::npos ||
                            d->behind_raid();
          auto r = serials.insert({ d->serial + L"|" + d->model, csmi });
          if (!r.second && csmi != r.first->second) {
            g_twins.insert(d->id);
            continue;
          }
        }
        if (g_smartctl_version.empty()) {
          std::string vi = jstr(d->j, { "smartctl", "version_info" });
          std::string rev = jstr(d->j, { "smartctl", "git_revision", "commit" });
          std::string date = jstr(d->j, { "smartctl", "git_revision", "date" });
          if (!vi.empty())
            g_smartctl_version = utf8_to_w(vi + (date.empty() ? "" : " (" + date + (rev.empty() ? "" : ", " + rev) + ")"));
        }
        auto st = tests.find({ d->id, d->serial });
        if (st == tests.end() && d->serial.empty())       // no answer this time
          st = std::find_if(tests.begin(), tests.end(), [&](const auto & t) { return t.first.first == d->id; });
        if (st != tests.end())
          d->selftest = st->second;
        worse |= note_rating(*d);
        g_drives.push_back(std::move(d));
      }
      for (auto & d : g_drives)
        log_rating(*d);
      const LRESULT list_top = SendMessageW(g_list, LB_GETTOPINDEX, 0, 0);
      SendMessageW(g_list, WM_SETREDRAW, FALSE, 0);
      SendMessageW(g_list, LB_RESETCONTENT, 0, 0);
      for (size_t i = 0; i < g_drives.size(); i++)
        SendMessageW(g_list, LB_ADDSTRING, 0, (LPARAM)L"");
      g_sel = g_drives.empty() ? -1 : 0;
      bool same = false;
      for (size_t i = 0; i < g_drives.size(); i++)
        if (!sel_dev.empty() && g_drives[i]->id == sel_dev) {
          g_sel = (int)i;
          same = true;
        }
      SendMessageW(g_list, LB_SETCURSEL, g_sel, 0);
      SendMessageW(g_list, LB_SETTOPINDEX, list_top, 0);
      SendMessageW(g_list, WM_SETREDRAW, TRUE, 0);
      InvalidateRect(g_list, nullptr, TRUE);
      if (!g_demo_dir.empty() && g_demo_select > 0 && g_demo_select < (int)g_drives.size()) {
        g_sel = g_demo_select;
        SendMessageW(g_list, LB_SETCURSEL, g_sel, 0);
      }
      layout();
      show_selection(same);
      if (worse)
        alarm();
      if (!g_demo_dir.empty() && g_demo_tab > 0 && g_demo_tab < 5) {
        TabCtrl_SetCurSel(g_tab, g_demo_tab);
        show_tab(g_demo_tab);
      }
      g_demo_select = g_demo_tab = 0;
      // First start: replace the start dialog by the main window
      if (g_splash) {
        if (g_export_file.empty()) {
          WINDOWPLACEMENT wpl = {};
          wpl.length = sizeof(wpl);
          if (load_placement(wpl)) {
            if (wpl.showCmd == SW_SHOWMINIMIZED)
              wpl.showCmd = SW_SHOWNORMAL;
            SetWindowPlacement(hwnd, &wpl);
          }
          else
            ShowWindow(hwnd, SW_SHOWNORMAL);
          SetForegroundWindow(hwnd);
          SetFocus(g_list);
        }
        DestroyWindow(g_splash);
        g_splash = nullptr;
      }
      return 0;
    }
    case WM_APP_TEXT: {
      std::unique_ptr<TextResult> r((TextResult *)lp);
      if ((int)wp != g_generation)
        return 0;
      for (size_t i = 0; i < g_drives.size(); i++) {
        if (g_drives[i]->id == r->id) {
          g_drives[i]->text = std::move(r->text);
          if ((int)i == g_sel)
            fill_raw(*g_drives[i], true);
          break;
        }
      }
      return 0;
    }
    case WM_APP_READDONE:
      if ((int)wp != g_generation)
        return 0;
      g_busy = false;
      KillTimer(hwnd, TIMER_ANIM);
      EnableWindow(g_btn[0], TRUE);
      {
        SYSTEMTIME t;
        GetLocalTime(&t);
        wchar_t tm[16];
        swprintf(tm, 16, L"%02u:%02u", t.wHour, t.wMinute);
        g_read_time = tm;
      }
      status_found();
      if (lp)
        set_status(tr(S_STAT_SCANFAIL));
      if (g_sel >= 0 && g_sel < (int)g_drives.size())
        fill_raw(*g_drives[g_sel], true);
      if (!g_export_file.empty() && lp) {
        PostQuitMessage(1);
        return 0;
      }
      if (!g_export_file.empty()) {
        // Command line export: format by file extension, then exit
        std::wstring f = g_export_file, ext = f.substr(f.find_last_of(L'.') + 1);
        for (auto & c : ext) c = towlower(c);
        ExportFormat fm = (ext == L"htm" || ext == L"html") ? ExportFormat::Html : ext == L"json" ? ExportFormat::Json
                        : ext == L"csv" ? ExportFormat::Csv : ExportFormat::Text;
        std::vector<const Drive *> list;
        for (auto & d : g_drives)
          list.push_back(d.get());
        std::wstring err;
        bool ok = export_drives(fm, f, list, err);
        PostQuitMessage(ok ? 0 : 1);
        return 0;
      }
      set_poll_timer();
      InvalidateRect(g_summary, nullptr, FALSE);
      if (g_pending_export >= 0) {
        ExportFormat f = (ExportFormat)g_pending_export;
        g_pending_export = -1;
        do_export(f);
      }
      return 0;
    case WM_APP_STRESULT: {
      std::unique_ptr<StResult> r((StResult *)lp);
      Drive * d = find_drive(r->dev);
      if (d)
        d->selftest.starting = false;
      if (!r->ok) {
        if (d && !r->abort)
          d->selftest.text = StText::None;
        update_selftest_controls();
        MessageBoxW(hwnd, fmt(tr(S_ST_START_FAILED), r->msg).c_str(), APP_NAME_W, MB_ICONWARNING);
        return 0;
      }
      if (d) {
        if (r->abort) {
          d->selftest.running = false;
          d->selftest.rereading = true;
          d->selftest.text = StText::Aborted;
          reread_drive_async(*d);
        }
        else {
          const int id = d->selftest.id + 1;
          d->selftest = SelfTestState();
          d->selftest.id = id;
          d->selftest.running = true;
          d->selftest.percent_done = 0;
          d->selftest.before = r->before;
          d->selftest.text = StText::Started;
          SetTimer(hwnd, TIMER_POLL, 1000, nullptr);   // soon, to see if the drive really does something
        }
        set_status(d->name() + L": " + selftest_text(d->selftest));
      }
      layout();
      update_selftest_controls();
      InvalidateRect(g_list, nullptr, FALSE);
      InvalidateRect(g_summary, nullptr, FALSE);
      return 0;
    }
    case WM_TIMER:
      if (wp == TIMER_POLL) {
        set_poll_timer();
        poll_selftests();
      }
      else if (wp == TIMER_AUTO) {
        // Not while a dialog is open (it may work with the drives shown) or the drives are being read
        if (g_busy || !IsWindowEnabled(hwnd))
          arm_auto_refresh(10000);
        else
          refresh(true);
      }
      else if (wp == TIMER_ANIM) {
        g_anim++;
        RECT rc;
        GetClientRect(hwnd, &rc);
        rc.top = rc.bottom - S(STATUS_H);
        InvalidateRect(hwnd, &rc, FALSE);
        if (g_splash)
          InvalidateRect(g_splash, nullptr, FALSE);
      }
      return 0;
    case WM_APP_POLL: {
      std::unique_ptr<PollResult> r((PollResult *)lp);
      Drive * d = find_drive(r->dev);
      // Not about a test that has been aborted or replaced by a new one meanwhile
      if (!d || !d->selftest.running || d->selftest.id != r->id)
        return 0;
      if (selftest_step(d->selftest, r->now)) {
        // Over: read the drive again to show the log
        d->selftest.rereading = true;
        reread_drive_async(*d);
        layout();                                 // the line with the progress is gone
      }
      update_selftest_controls();
      InvalidateRect(g_list, nullptr, FALSE);
      InvalidateRect(g_summary, nullptr, FALSE);
      return 0;
    }
    case WM_APP_REREAD: {
      std::unique_ptr<Drive> nd((Drive *)lp);
      std::wstring not_run;                      // drive that did not run the test
      for (auto & d : g_drives) {
        if (d->id != nd->id)
          continue;
        SelfTestState st = d->selftest;
        const bool over = st.rereading;
        st.rereading = false;
        if (!st.running && nd->selftest.running)
          selftest_adopt(st, selftest_snap(nd->j));
        nd->selftest = st;
        // Without an answer the old data is better than nothing
        if (nd->read_ok) {
          d = std::move(nd);
          const bool worse = note_rating(*d);
          log_rating(*d);
          if (worse)
            alarm();
        }
        else
          d->selftest = st;
        set_status(d->name() + L": " + selftest_text(st));
        set_poll_timer();
        if (over && st.text == StText::NotRun && !d->selftest_no_log)
          not_run = d->model + L" – " + d->name_letters();
        break;
      }
      layout();
      show_selection();
      InvalidateRect(g_list, nullptr, FALSE);
      if (!not_run.empty())
        MessageBoxW(hwnd, (not_run + L"\n\n" + tr(S_ST_NOT_RUN_WHY)).c_str(), APP_NAME_W, MB_ICONINFORMATION);
      return 0;
    }
    case WM_APP_DBDONE: {
      std::unique_ptr<std::wstring> detail((std::wstring *)lp);
      db_update_done((DbUpdate)wp, *detail);
      return 0;
    }
    case WM_ACTIVATE:
      // Windows gives the keyboard to the main window, not to the control that had it
      if (LOWORD(wp) == WA_INACTIVE) {
        HWND f = GetFocus();
        g_last_focus = f && IsChild(hwnd, f) ? f : nullptr;
      }
      break;
    case WM_SETFOCUS: {
      const bool ok = g_last_focus && IsChild(hwnd, g_last_focus) && IsWindowVisible(g_last_focus) && IsWindowEnabled(g_last_focus);
      SetFocus(ok ? g_last_focus : g_list);
      return 0;
    }
    case WM_CLOSE:
      if (!g_splash)                             // before that the window does not have its saved position yet
        save_placement();
      DestroyWindow(hwnd);
      return 0;
    case WM_DESTROY:
      PostQuitMessage(g_export_file.empty() ? 0 : 1);   // closed before anything was saved
      return 0;
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---------------------------------------------------------------------------

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR, int show)
{
  g_inst = inst;
  int argc = 0;
  bool db_update = false;
  LPWSTR * argv = CommandLineToArgvW(GetCommandLineW(), &argc);
  for (int i = 1; i < argc; i++) {
    if (!wcscmp(argv[i], L"--demo") && i + 1 < argc)
      g_demo_dir = argv[++i];
    else if (!wcscmp(argv[i], L"--export") && i + 1 < argc)
      g_export_file = argv[++i];
    else if (!wcscmp(argv[i], L"--hide-serials"))
      g_cli_hide = true;
    else if (!wcscmp(argv[i], L"--eventlog"))
      g_cli_eventlog = true;
    else if (!wcscmp(argv[i], L"--update-drivedb"))
      db_update = true;
    else if (!wcscmp(argv[i], L"--demo-delay") && i + 1 < argc)
      g_demo_delay = _wtoi(argv[++i]);
    else if (!wcscmp(argv[i], L"--demo-dpi") && i + 1 < argc)
      g_demo_dpi = _wtoi(argv[++i]);
    else if (!wcscmp(argv[i], L"--select") && i + 1 < argc)
      g_demo_select = _wtoi(argv[++i]);
    else if (!wcscmp(argv[i], L"--tab") && i + 1 < argc)
      g_demo_tab = _wtoi(argv[++i]);
  }
  LocalFree(argv);

  std::wstring dir = exe_dir();
  g_smartctl = dir + L"\\smartctl\\smartctl.exe";
  if (GetFileAttributesW(g_smartctl.c_str()) == INVALID_FILE_ATTRIBUTES &&
      GetFileAttributesW((dir + L"\\smartctl.exe").c_str()) != INVALID_FILE_ATTRIBUTES)
    g_smartctl = dir + L"\\smartctl.exe";

  if (db_update) {
    std::wstring detail;
    DbUpdate r = update_drivedb(g_smartctl, detail);
    return r == DbUpdate::Updated || r == DbUpdate::Current ? 0 : 1;
  }

  load_settings();
  find_db_arg();

  INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_LISTVIEW_CLASSES | ICC_TAB_CLASSES | ICC_PROGRESS_CLASS | ICC_LINK_CLASS | ICC_BAR_CLASSES | ICC_STANDARD_CLASSES };
  InitCommonControlsEx(&icc);
  Gdiplus::GdiplusStartupInput gsi;
  Gdiplus::GdiplusStartup(&g_gdiplus_token, &gsi, nullptr);

  WNDCLASSEXW wc = { sizeof(wc) };
  wc.lpfnWndProc = summary_proc;
  wc.hInstance = inst;
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.lpszClassName = L"DTBSummary";
  RegisterClassExW(&wc);

  wc.lpfnWndProc = splash_proc;
  wc.lpszClassName = L"DTBSplash";
  RegisterClassExW(&wc);

  wc.lpfnWndProc = wnd_proc;
  wc.lpszClassName = L"DriveToolboxMain";
  wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(IDI_APP));
  wc.hIconSm = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON),
                                 GetSystemMetrics(SM_CYSMICON), 0);
  RegisterClassExW(&wc);

  UINT dpi = g_demo_dpi > 0 ? g_demo_dpi : GetDpiForSystem();
  HWND hwnd = CreateWindowExW(0, L"DriveToolboxMain", L"FixSomeBits DriveToolbox", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                              CW_USEDEFAULT, CW_USEDEFAULT, MulDiv(1200, dpi, 96), MulDiv(800, dpi, 96),
                              nullptr, nullptr, inst, nullptr);
  if (!hwnd)                                     // nobody would ever end the message loop
    return 1;
  (void)show;
  // The main window stays hidden until the drives have been read (WM_APP_PHASE1);
  // until then the start dialog shows the progress.
  g_splash = create_splash(inst);
  refresh();

  MSG m;
  while (GetMessageW(&m, nullptr, 0, 0)) {
    if (!g_splash && IsDialogMessageW(hwnd, &m))     // Tab, Space and arrow keys
      continue;
    TranslateMessage(&m);
    DispatchMessageW(&m);
  }
  Gdiplus::GdiplusShutdown(g_gdiplus_token);
  // Not "return": threads may still be reading drives, and this way nothing they use is destroyed before they end
  ExitProcess((UINT)m.wParam);
}
