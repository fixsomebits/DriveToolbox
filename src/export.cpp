// SPDX-License-Identifier: GPL-3.0-or-later
// DriveToolbox - drive information and S.M.A.R.T. status
// Copyright (c) 2026 Markus Debus
//
// Save results as HTML report, text (smartctl -x), JSON or CSV.

#include <cstring>
#include <windows.h>
#include <cstdio>
#include "export.h"
#include "lang.h"
#include "util.h"
#include "version.h"

std::wstring health_text(Health h)
{
  switch (h) {
    case Health::Good:    return tr(S_H_GOOD);
    case Health::Caution: return tr(S_H_CAUTION);
    case Health::Bad:     return tr(S_H_BAD);
    default:              return tr(S_H_UNKNOWN);
  }
}

static const char * health_css(Health h)
{
  switch (h) {
    case Health::Good:    return "good";
    case Health::Caution: return "caution";
    case Health::Bad:     return "bad";
    default:              return "unknown";
  }
}

static std::string u8(const std::wstring & s) { return w_to_utf8(s); }
static std::string h8(const std::wstring & s) { return html_escape(w_to_utf8(s)); }

static bool write_file(const std::wstring & path, const std::string & data, std::wstring & err)
{
  HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (h == INVALID_HANDLE_VALUE) {
    wchar_t buf[512];
    FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, GetLastError(), 0, buf, 512, nullptr);
    err = buf;
    return false;
  }
  DWORD n = 0;
  BOOL ok = WriteFile(h, data.data(), (DWORD)data.size(), &n, nullptr);
  CloseHandle(h);
  if (!ok || n != data.size()) {
    err = L"WriteFile";
    return false;
  }
  return true;
}

// Not read again by an automatic refresh, but the report has the current time
static bool old_values(const Drive & d) { return d.asleep && d.read_ok; }

static std::wstring temp_str(const Drive & d)
{
  return d.temperature > 0 ? fmt_int(d.temperature) + L" °C" : tr(S_NA);
}

static std::wstring life_str(const Drive & d)
{
  int l = life_left(d);
  return l >= 0 ? fmt_int(l) + L" %" : tr(S_NA);
}

// ---------------------------------------------------------------------------
// HTML

static std::string html_kv(const wchar_t * k, const std::wstring & v)
{
  return "<tr><th>" + h8(k) + "</th><td>" + h8(v.empty() ? tr(S_NA) : v) + "</td></tr>\n";
}

static std::string html_drive(const Drive & d, int idx)
{
  std::string s;
  s += "<section class=\"drive " + std::string(health_css(d.health)) + "\" id=\"d" + std::to_string(idx) + "\">\n";
  s += "<div class=\"head\"><div class=\"badge\">" + h8(health_text(d.health)) + "</div><div>";
  s += "<h2>" + h8(d.model.empty() ? d.name() : d.model) + "</h2>";
  s += "<div class=\"sub\">" + h8(d.type_label()) + " · " + h8(fmt_capacity(d.capacity_bytes)) +
       " · " + h8(d.interface_str) + " · " + h8(d.name_letters()) + "</div></div></div>\n";

  // Tiles
  struct { StrId label; std::wstring value; } tiles[] = {
    { S_T_TEMP, temp_str(d) },
    { S_T_HOURS, d.power_on_hours >= 0 ? fmt_int(d.power_on_hours) + L" h" : tr(S_NA) },
    { S_T_CYCLES, d.power_cycles >= 0 ? fmt_int(d.power_cycles) : tr(S_NA) },
    { S_T_WRITTEN, fmt_bytes(d.bytes_written) },
    { S_T_READ, fmt_bytes(d.bytes_read) },
    { S_T_LIFE, life_str(d) },
  };
  s += "<div class=\"tiles\">";
  for (const auto & t : tiles)
    s += "<div class=\"tile\"><span>" + h8(tr(t.label)) + "</span><b>" + h8(t.value) + "</b></div>";
  s += "</div>\n";

  // Findings
  s += "<h3>" + h8(tr(S_FINDINGS)) + "</h3><ul class=\"findings\">";
  bool any = false;
  if (old_values(d))
    s += "<li class=\"info\">" + h8(tr(S_OLD_VALUES)) + "</li>";
  for (const auto & f : d.findings) {
    s += "<li class=\"" + std::string(health_css(f.level == Health::Good ? Health::Good : f.level)) +
         (f.level == Health::Good ? " info" : "") + "\">" + h8(f.text) + "</li>";
    any = true;
  }
  if (!any)
    s += "<li class=\"good\">" + h8(tr(S_NO_FINDINGS)) + "</li>";
  s += "</ul>\n";

  // Identification
  s += "<table class=\"kv\">";
  s += html_kv(tr(S_MODEL), d.model);
  if (!d.family.empty())
    s += html_kv(tr(S_FAMILY), d.family);
  s += html_kv(tr(S_SERIAL), shown_serial(d));
  s += html_kv(tr(S_FIRMWARE), d.firmware);
  s += html_kv(tr(S_CAPACITY), d.capacity_bytes ? fmt_capacity(d.capacity_bytes) + L" (" + fmt_int((int64_t)d.capacity_bytes) + L" Bytes)" : L"");
  s += html_kv(tr(S_INTERFACE), d.interface_str);
  s += html_kv(tr(S_DEVICE), d.name_letters());
  s += html_kv(tr(S_SMARTCTL_NAME), d.smartctl_name());
  s += "</table>\n";

  // Attributes (same columns for ATA and NVMe)
  std::vector<AttrRow> rows = attr_rows(d);
  if (!rows.empty()) {
    s += "<h3>" + h8(tr(S_TAB_ATTR)) + "</h3><table class=\"grid\"><tr>";
    const StrId cols[7] = { S_C_ID, S_C_ATTR, S_C_VALUE, S_C_WORST, S_C_THRESH, S_C_RAW, S_C_STATUS };
    for (StrId c : cols)
      s += "<th>" + h8(tr(c)) + "</th>";
    s += "</tr>\n";
    for (const auto & r : rows) {
      const char * cls = r.level == Health::Bad ? " class=\"bad\"" : r.level == Health::Caution ? " class=\"caution\"" : "";
      s += std::string("<tr") + cls + "><td>" + h8(r.id) + "</td><td>" + h8(r.name) + "</td><td>" + h8(r.value) +
           "</td><td>" + h8(r.worst) + "</td><td>" + h8(r.thresh) + "</td><td>" + h8(r.raw) + "</td><td>" + h8(r.status) +
           "</td></tr>\n";
    }
    s += "</table>\n";
  }

  // Self-test log (last entries)
  const json & j = d.j;
  const json * stl = jget(j, { "ata_smart_self_test_log", "extended", "table" });
  if (!stl) stl = jget(j, { "ata_smart_self_test_log", "standard", "table" });
  if (!stl) stl = jget(j, { "nvme_self_test_log", "table" });
  if (stl && stl->is_array() && !stl->empty()) {
    s += "<h3>" + h8(tr(S_TAB_SELFTEST)) + "</h3><table class=\"grid\"><tr><th>" + h8(tr(S_C_NUM)) + "</th><th>" +
         h8(tr(S_C_TYPE)) + "</th><th>" + h8(tr(S_C_STATUS)) + "</th><th>" + h8(tr(S_C_HOURS)) + "</th></tr>\n";
    // Oldest first, as in the window; the last 10 only
    int n = 0;
    for (auto it = stl->rbegin(); it != stl->rend(); ++it) {
      const json & e = *it;
      if (++n + 10 <= (int)stl->size())
        continue;
      std::string type = jstr(e, { "type", "string" });
      if (type.empty()) type = jstr(e, { "self_test_code", "string" });
      std::string st = jstr(e, { "status", "string" });
      if (st.empty()) st = jstr(e, { "self_test_result", "string" });
      int64_t hrs = jint(e, { "lifetime_hours" }, jint(e, { "power_on_hours" }, -1));
      s += "<tr><td>" + std::to_string(n) + "</td><td>" + html_escape(type) + "</td><td>" + html_escape(st) + "</td><td>" +
           (hrs >= 0 ? std::to_string(hrs) : std::string("-")) + "</td></tr>\n";
    }
    s += "</table>\n";
  }
  s += "</section>\n";
  return s;
}

static std::string html_report(const std::vector<const Drive *> & drives)
{
  std::string s;
  s += "<!DOCTYPE html>\n<html lang=\"" + std::string(lang_code()) + "\"><head><meta charset=\"utf-8\">\n";
  s += "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n";
  s += "<title>" + h8(std::wstring(tr(S_REPORT_TITLE)) + L" – " + computer_name()) + "</title>\n<style>\n";
  s +=
    "body{font-family:'Segoe UI',system-ui,sans-serif;background:#f1f5f9;color:#0f172a;margin:0;padding:24px;font-size:14px}\n"
    "header{max-width:1000px;margin:0 auto 20px}\n"
    "header h1{margin:0;font-size:26px}header p{margin:4px 0 0;color:#64748b}\n"
    ".overview{max-width:1000px;margin:0 auto 24px;display:grid;grid-template-columns:repeat(auto-fill,minmax(230px,1fr));gap:10px}\n"
    ".ov{background:#fff;border-radius:10px;padding:10px 14px;border-left:8px solid #6b7280;text-decoration:none;color:inherit;box-shadow:0 1px 3px rgba(0,0,0,.08)}\n"
    ".ov b{display:block}.ov span{color:#64748b;font-size:12px}\n"
    ".ov.good{border-color:#16a34a}.ov.caution{border-color:#f59e0b}.ov.bad{border-color:#dc2626}\n"
    ".drive{max-width:1000px;margin:0 auto 24px;background:#fff;border-radius:12px;padding:20px 24px;box-shadow:0 1px 3px rgba(0,0,0,.1);border-top:8px solid #6b7280}\n"
    ".drive.good{border-color:#16a34a}.drive.caution{border-color:#f59e0b}.drive.bad{border-color:#dc2626}\n"
    ".head{display:flex;gap:18px;align-items:center}\n"
    ".badge{min-width:110px;height:110px;border-radius:55px;display:flex;align-items:center;justify-content:center;color:#fff;font-weight:700;font-size:20px;background:#6b7280}\n"
    ".good .badge{background:#16a34a}.caution .badge{background:#f59e0b}.bad .badge{background:#dc2626}\n"
    "h2{margin:0;font-size:22px}.sub{color:#64748b;margin-top:4px}\n"
    ".tiles{display:grid;grid-template-columns:repeat(6,1fr);gap:10px;margin:18px 0}\n"
    ".tile{background:#f8fafc;border-radius:10px;padding:10px}.tile span{display:block;color:#64748b;font-size:12px}.tile b{font-size:18px}\n"
    "h3{font-size:16px;margin:18px 0 8px}\n"
    "ul.findings{list-style:none;padding:0;margin:0}ul.findings li{padding:6px 10px;margin:4px 0;border-radius:6px;background:#f8fafc;border-left:6px solid #6b7280}\n"
    "ul.findings li.good{border-color:#16a34a}ul.findings li.caution{border-color:#f59e0b;background:#fffbeb}ul.findings li.bad{border-color:#dc2626;background:#fef2f2}ul.findings li.info{border-color:#3b82f6}\n"
    "table{border-collapse:collapse;width:100%;margin-top:6px}\n"
    "table.kv th{text-align:left;width:32%;color:#64748b;font-weight:400;padding:4px 8px}table.kv td{padding:4px 8px}\n"
    "table.grid th{background:#f1f5f9;text-align:left;padding:5px 8px;font-weight:600}table.grid td{padding:4px 8px;border-bottom:1px solid #e2e8f0}\n"
    "table.grid tr.caution td{background:#fffbeb}table.grid tr.bad td{background:#fef2f2;color:#b91c1c}\n"
    "footer{max-width:1000px;margin:0 auto;color:#94a3b8;font-size:12px}\n"
    "@media print{body{background:#fff;padding:0}.drive{box-shadow:none;page-break-inside:avoid}}\n"
    "@media (max-width:700px){.tiles{grid-template-columns:repeat(2,1fr)}}\n";
  s += "</style></head><body>\n<header><h1>" + h8(tr(S_REPORT_TITLE)) + "</h1><p>" +
       h8(std::wstring(tr(S_REPORT_COMPUTER)) + L": " + computer_name() + L" · " + tr(S_REPORT_DATE) + L": " + now_string(false)) +
       "</p></header>\n<div class=\"overview\">";
  int i = 0;
  for (const Drive * d : drives) {
    s += "<a class=\"ov " + std::string(health_css(d->health)) + "\" href=\"#d" + std::to_string(i++) + "\"><b>" +
         h8(d->model) + "</b><span>" + h8(health_text(d->health)) + " · " + h8(d->type_label()) + " · " +
         h8(fmt_capacity(d->capacity_bytes)) + "</span></a>";
  }
  s += "</div>\n";
  i = 0;
  for (const Drive * d : drives)
    s += html_drive(*d, i++);
  s += "<footer>" + h8(fmt(tr(S_REPORT_CREATED_WITH), std::wstring(L"FixSomeBits DriveToolbox " APP_VERSION_W))) +
       " · https://github.com/fixsomebits/DriveToolbox</footer>\n</body></html>\n";
  return s;
}

// ---------------------------------------------------------------------------
// Text, JSON, CSV

static std::string text_report(const std::vector<const Drive *> & drives)
{
  std::string s;
  s += u8(std::wstring(L"FixSomeBits DriveToolbox " APP_VERSION_W L" – ") + tr(S_REPORT_TITLE)) + "\r\n";
  s += u8(std::wstring(tr(S_REPORT_COMPUTER)) + L": " + computer_name() + L"\r\n" + tr(S_REPORT_DATE) + L": " + now_string(false)) + "\r\n\r\n";
  for (const Drive * d : drives) {
    s += "==============================================================================\r\n";
    s += u8(d->model) + "  –  " + u8(d->name_letters()) + "  –  " + d->dev_name + " -d " + d->dev_type + "  –  " + u8(tr(S_FINDINGS)) + ": " + u8(health_text(d->health)) + "\r\n";
    if (old_values(*d))
      s += "  - " + u8(tr(S_OLD_VALUES)) + "\r\n";
    for (const auto & f : d->findings)
      s += "  - " + u8(f.text) + "\r\n";
    s += "==============================================================================\r\n";
    // Normalize line endings
    const std::string src = shown_text(*d);
    std::string t;
    for (size_t i = 0; i < src.size(); i++) {
      if (src[i] == '\n' && (i == 0 || src[i - 1] != '\r'))
        t += '\r';
      t += src[i];
    }
    s += t + "\r\n\r\n";
  }
  return "\xEF\xBB\xBF" + s;
}

static std::string json_report(const std::vector<const Drive *> & drives)
{
  json r;
  r["tool"] = "FixSomeBits DriveToolbox";
  r["tool_version"] = APP_VERSION;
  r["computer"] = u8(computer_name());
  r["created"] = u8(now_string(false));
  r["drives"] = json::array();
  for (const Drive * d : drives) {
    json e;
    e["device"] = d->dev_name;
    e["type"] = d->dev_type;
    if (d->disk_no >= 0)
      e["disk_number"] = d->disk_no;
    if (!d->letters.empty())
      e["drive_letters"] = u8(d->letters);
    static const char * const hn[] = { "unknown", "good", "caution", "bad" };
    e["health"] = hn[(int)d->health + 1];
    if (old_values(*d))
      e["older_values"] = true;                 // in standby, not read again
    e["findings"] = json::array();
    for (const auto & f : d->findings)
      e["findings"].push_back({ { "level", hn[(int)f.level + 1] }, { "text", u8(f.text) } });
    e["smartctl"] = shown_json(*d);
    r["drives"].push_back(e);
  }
  return r.dump(2, ' ', false, json::error_handler_t::replace) + "\n";
}

static std::string csv_field(const std::wstring & v)
{
  std::string s = u8(v);
  // Text from a drive must not become a formula in Excel
  if (!s.empty() && strchr("=+-@\t", s[0]))
    s.insert(s.begin(), '\'');
  bool quote = s.find_first_of(";,\"\r\n") != std::string::npos;
  if (!quote)
    return s;
  std::string r = "\"";
  for (char c : s) {
    if (c == '"')
      r += '"';
    r += c;
  }
  return r + "\"";
}

static std::string csv_report(const std::vector<const Drive *> & drives)
{
  const wchar_t sepc = (current_language() == L_EN) ? L',' : L';';
  const std::string sep(1, (char)sepc);
  std::vector<std::wstring> head = {
    tr(S_DEVICE), tr(S_MODEL), tr(S_SERIAL), tr(S_FIRMWARE), tr(S_INTERFACE), tr(S_CAPACITY) + std::wstring(L" (GB)"),
    tr(S_FINDINGS), tr(S_T_LIFE) + std::wstring(L" (%)"), tr(S_T_TEMP) + std::wstring(L" (°C)"), tr(S_T_HOURS),
    tr(S_T_CYCLES), tr(S_T_WRITTEN) + std::wstring(L" (GB)"), tr(S_T_READ) + std::wstring(L" (GB)"), tr(S_C_DESC), tr(S_SMARTCTL_NAME) };
  std::string s = "\xEF\xBB\xBF";
  for (size_t i = 0; i < head.size(); i++)
    s += (i ? sep : "") + csv_field(head[i]);
  s += "\r\n";
  auto num = [](int64_t v) { return v >= 0 ? std::to_wstring(v) : std::wstring(); };
  auto gb = [](int64_t b) { return b >= 0 ? std::to_wstring((b + 500000000) / 1000000000) : std::wstring(); };
  for (const Drive * d : drives) {
    std::wstring notes = old_values(*d) ? tr(S_OLD_VALUES) : L"";
    for (const auto & f : d->findings)
      notes += (notes.empty() ? L"" : L" | ") + f.text;
    std::vector<std::wstring> row = {
      d->name_letters(), d->model, shown_serial(*d), d->firmware, d->type_label(),
      gb((int64_t)d->capacity_bytes), health_text(d->health), num(life_left(*d)), num(d->temperature),
      num(d->power_on_hours), num(d->power_cycles), gb(d->bytes_written), gb(d->bytes_read), notes, utf8_to_w(d->dev_name + " -d " + d->dev_type) };
    for (size_t i = 0; i < row.size(); i++)
      s += (i ? sep : "") + csv_field(row[i]);
    s += "\r\n";
  }
  return s;
}

bool export_drives(ExportFormat f, const std::wstring & path,
                   const std::vector<const Drive *> & drives, std::wstring & err)
{
  std::string data;
  switch (f) {
    case ExportFormat::Html: data = html_report(drives); break;
    case ExportFormat::Text: data = text_report(drives); break;
    case ExportFormat::Json: data = json_report(drives); break;
    case ExportFormat::Csv:  data = csv_report(drives); break;
  }
  return write_file(path, data, err);
}
