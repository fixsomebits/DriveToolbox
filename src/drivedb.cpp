// SPDX-License-Identifier: GPL-3.0-or-later
// DriveToolbox - drive information and S.M.A.R.T. status
// Copyright (c) 2026 Markus Debus
//
// Update of the smartmontools drive database. The database tells smartctl what the S.M.A.R.T.
// attributes of a drive model mean and how to talk to a USB adapter.
//
// smartmontools has a script for this (update-smart-drivedb), but it needs GnuPG, which hardly any
// Windows computer has. What it does is no magic, though, and Windows brings everything that is needed.

#define NOMINMAX
#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <vector>

#include "drivedb.h"
#include "dbkey.h"
#include "drive.h"
#include "util.h"
#include "version.h"

// The branch must fit the bundled smartctl
#define DB_BRANCH "8.0"
static const wchar_t * const DB_HOST = L"raw.githubusercontent.com";
static const wchar_t * const DB_PATH = L"/smartmontools/smartmontools/refs/heads/drivedb/" DB_BRANCH "/drivedb/drivedb.h";

// ---------------------------------------------------------------------------
// Files

static std::string load(const std::wstring & path)
{
  std::ifstream in(path.c_str(), std::ios::binary);
  std::stringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

static bool save(const std::wstring & path, const std::string & data)
{
  HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (h == INVALID_HANDLE_VALUE)
    return false;
  DWORD n = 0;
  bool ok = WriteFile(h, data.data(), (DWORD)data.size(), &n, nullptr) && n == data.size() && FlushFileBuffers(h);
  CloseHandle(h);
  if (!ok)
    DeleteFileW(path.c_str());
  return ok;
}

std::wstring drivedb_file(const std::wstring & smartctl)
{
  return smartctl.substr(0, smartctl.find_last_of(L'\\') + 1) + L"drivedb.h";
}

// { "VERSION: 8.0/6366 2026-11-29 13:16:31 +0000 24ff7d63e1bc",
struct DbVersion { std::string branch, date; long rev = -1; };

static DbVersion parse_version(const std::string & db)
{
  DbVersion v;
  static const char TAG[] = "\"VERSION: ";
  size_t p = db.find(TAG);
  if (p == std::string::npos)
    return v;
  p += sizeof(TAG) - 1;
  size_t e = db.find('"', p);
  if (e == std::string::npos || e - p > 100)
    return v;
  std::istringstream s(db.substr(p, e - p));
  std::string ver;
  s >> ver >> v.date;
  size_t slash = ver.find('/');
  v.branch = ver.substr(0, slash);
  if (slash != std::string::npos && slash + 1 < ver.size() && isdigit((unsigned char)ver[slash + 1]))
    v.rev = strtol(ver.c_str() + slash + 1, nullptr, 10);
  return v;
}

static std::wstring version_text(const DbVersion & v)
{
  if (v.branch.empty())
    return L"";
  return utf8_to_w(v.branch + (v.rev >= 0 ? "/" + std::to_string(v.rev) : "") + (v.date.empty() ? "" : " " + v.date));
}

std::wstring drivedb_version(const std::wstring & file) { return version_text(parse_version(load(file))); }

// ---------------------------------------------------------------------------
// Download (HTTPS only, certificates are checked by WinHTTP)

struct Http {
  HINTERNET h;
  explicit Http(HINTERNET x) : h(x) {}
  ~Http() { if (h) WinHttpCloseHandle(h); }
  Http(const Http &) = delete;
  Http & operator=(const Http &) = delete;
};

static bool download(HINTERNET conn, const std::wstring & path, size_t max_size, std::string & out, std::wstring & err)
{
  out.clear();
  Http req(WinHttpOpenRequest(conn, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
  if (!req.h ||
      !WinHttpSendRequest(req.h, L"Cache-Control: no-cache\r\n", (DWORD)-1, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
      !WinHttpReceiveResponse(req.h, nullptr)) {
    err = L"WinHTTP " + std::to_wstring(GetLastError());
    return false;
  }
  DWORD status = 0, sz = sizeof(status);
  WinHttpQueryHeaders(req.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &sz, WINHTTP_NO_HEADER_INDEX);
  if (status != 200) {
    err = L"HTTP " + std::to_wstring(status);
    return false;
  }
  const ULONGLONG start = GetTickCount64();
  for (;;) {
    char buf[16384];
    DWORD n = 0;
    if (!WinHttpReadData(req.h, buf, sizeof(buf), &n)) {
      err = L"WinHTTP " + std::to_wstring(GetLastError());
      return false;
    }
    if (!n)
      break;
    out.append(buf, n);
    if (GetTickCount64() - start > 60000) {       // every single read has a timeout, all of them together need one, too
      err = L"> 60 s";
      return false;
    }
    if (out.size() > max_size) {
      err = L"> " + std::to_wstring(max_size) + L" bytes";
      return false;
    }
  }
  return true;
}

// ---------------------------------------------------------------------------
// Signature: OpenPGP (RFC 9580), but only the one kind that is used here: detached, binary, version 4, RSA

static std::vector<uint8_t> dearmor(const std::string & asc)
{
  std::vector<uint8_t> r;
  size_t p = asc.find("-----BEGIN PGP SIGNATURE-----");
  if (p == std::string::npos)
    return r;
  // The headers end with an empty line
  size_t a = asc.find("\n\n", p), b = asc.find("\n\r\n", p);
  p = std::min(a, b);
  if (p == std::string::npos)
    return r;
  uint32_t acc = 0;
  int bits = 0;
  for (; p < asc.size(); p++) {
    char c = asc[p];
    int v = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : c == '/' ? 63 : -1;
    if (v < 0) {
      if (c == '\n' || c == '\r')
        continue;
      break;                                      // '=': padding or checksum; '-': the end
    }
    acc = acc << 6 | (uint32_t)v;
    if ((bits += 6) >= 8)
      r.push_back((uint8_t)(acc >> (bits -= 8)));
  }
  return r;
}

static bool hash_data(const wchar_t * alg, const std::string & data, const std::vector<uint8_t> & tail, std::vector<uint8_t> & digest)
{
  BCRYPT_ALG_HANDLE a = nullptr;
  BCRYPT_HASH_HANDLE h = nullptr;
  bool ok = BCryptOpenAlgorithmProvider(&a, alg, nullptr, 0) >= 0 &&
            BCryptCreateHash(a, &h, nullptr, 0, nullptr, 0, 0) >= 0 &&
            BCryptHashData(h, (PUCHAR)data.data(), (ULONG)data.size(), 0) >= 0 &&
            BCryptHashData(h, (PUCHAR)tail.data(), (ULONG)tail.size(), 0) >= 0 &&
            BCryptFinishHash(h, digest.data(), (ULONG)digest.size(), 0) >= 0;
  if (h) BCryptDestroyHash(h);
  if (a) BCryptCloseAlgorithmProvider(a, 0);
  return ok;
}

static bool rsa_ok(const wchar_t * alg, std::vector<uint8_t> & digest, std::vector<uint8_t> & sig)
{
  static const uint8_t E[3] = { 1, 0, 1 };
  std::vector<uint8_t> blob(sizeof(BCRYPT_RSAKEY_BLOB));
  BCRYPT_RSAKEY_BLOB hd = { BCRYPT_RSAPUBLIC_MAGIC, 4096, sizeof(E), sizeof(DRIVEDB_KEY_N), 0, 0 };
  memcpy(blob.data(), &hd, sizeof(hd));
  blob.insert(blob.end(), E, E + sizeof(E));
  blob.insert(blob.end(), DRIVEDB_KEY_N, DRIVEDB_KEY_N + sizeof(DRIVEDB_KEY_N));
  BCRYPT_ALG_HANDLE a = nullptr;
  BCRYPT_KEY_HANDLE k = nullptr;
  BCRYPT_PKCS1_PADDING_INFO pad = { alg };
  bool ok = BCryptOpenAlgorithmProvider(&a, BCRYPT_RSA_ALGORITHM, nullptr, 0) >= 0 &&
            BCryptImportKeyPair(a, nullptr, BCRYPT_RSAPUBLIC_BLOB, &k, blob.data(), (ULONG)blob.size(), 0) >= 0 &&
            BCryptVerifySignature(k, &pad, digest.data(), (ULONG)digest.size(), sig.data(), (ULONG)sig.size(), BCRYPT_PAD_PKCS1) == 0;
  if (k) BCryptDestroyKey(k);
  if (a) BCryptCloseAlgorithmProvider(a, 0);
  return ok;
}

bool drivedb_signature_ok(const std::string & data, const std::string & asc)
{
  const std::vector<uint8_t> p = dearmor(asc);
  // Packet header: signature packet with a length of two bytes, in the old or the new format
  if (p.size() < 16)
    return false;
  size_t o, len;
  if (p[0] == 0x89) { len = p[1] << 8 | p[2]; o = 3; }
  else if (p[0] == 0xC2 && p[1] >= 192 && p[1] < 224) { len = ((p[1] - 192) << 8) + p[2] + 192; o = 3; }
  else return false;
  if (len < 12 || o + len > p.size())
    return false;
  const uint8_t * s = p.data() + o;
  // Version 4, signature of binary data, RSA, SHA-256 or SHA-512
  if (s[0] != 4 || s[1] != 0 || s[2] != 1 || (s[3] != 8 && s[3] != 10))
    return false;
  const wchar_t * alg = s[3] == 8 ? BCRYPT_SHA256_ALGORITHM : BCRYPT_SHA512_ALGORITHM;
  size_t hashed = 6 + (size_t)(s[4] << 8 | s[5]);
  if (hashed + 2 > len)
    return false;
  size_t i = hashed + 2 + (size_t)(s[hashed] << 8 | s[hashed + 1]);  // the part that is not hashed says nothing we could trust
  if (i + 4 > len)
    return false;
  size_t bits = (size_t)(s[i + 2] << 8 | s[i + 3]), n = (bits + 7) / 8;
  i += 4;
  if (!n || n > sizeof(DRIVEDB_KEY_N) || i + n > len)
    return false;
  std::vector<uint8_t> sig(sizeof(DRIVEDB_KEY_N) - n, 0);            // OpenPGP drops leading zeros, Windows wants them
  sig.insert(sig.end(), s + i, s + i + n);

  std::vector<uint8_t> tail(s, s + hashed);
  const uint32_t h = (uint32_t)hashed;
  for (uint8_t b : { (uint8_t)4, (uint8_t)0xFF, (uint8_t)(h >> 24), (uint8_t)(h >> 16), (uint8_t)(h >> 8), (uint8_t)h })
    tail.push_back(b);
  std::vector<uint8_t> digest(s[3] == 8 ? 32 : 64);
  return hash_data(alg, data, tail, digest) && rsa_ok(alg, digest, sig);
}

// ---------------------------------------------------------------------------

DbUpdate update_drivedb(const std::wstring & smartctl, std::wstring & detail)
{
  detail.clear();
  std::string db, asc;
  {
    Http ses(WinHttpOpen(L"DriveToolbox/" APP_VERSION_W, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (ses.h)
      WinHttpSetTimeouts(ses.h, 10000, 10000, 15000, 15000);
    Http con(ses.h ? WinHttpConnect(ses.h, DB_HOST, INTERNET_DEFAULT_HTTPS_PORT, 0) : nullptr);
    if (!con.h) {
      detail = L"WinHTTP " + std::to_wstring(GetLastError());
      return DbUpdate::Download;
    }
    if (!download(con.h, DB_PATH, 4 << 20, db, detail) || !download(con.h, std::wstring(DB_PATH) + L".asc", 10000, asc, detail))
      return DbUpdate::Download;
  }
  if (!drivedb_signature_ok(db, asc))
    return DbUpdate::Signature;

  // An old database has a good signature, too. So nobody can send us back in time
  const std::wstring file = drivedb_file(smartctl), fresh = file + L".new";
  const DbVersion now = parse_version(load(file)), next = parse_version(db);
  detail = version_text(next);
  if (next.branch != DB_BRANCH || next.rev < 0)
    return DbUpdate::Rejected;
  if (now.branch == next.branch && now.rev >= next.rev) {
    detail = version_text(now);
    return DbUpdate::Current;
  }

  if (!save(fresh, db)) {
    detail = fresh;
    return DbUpdate::Write;
  }
  std::string out;
  unsigned code = 0;
  if (!run_process(smartctl, L"-B drivedb.h.new -P showall", out, code, 60000, smartctl.substr(0, smartctl.find_last_of(L'\\'))) || code) {
    DeleteFileW(fresh.c_str());
    return DbUpdate::Rejected;
  }
  // smartctl may be reading the old one at the moment
  for (int i = 0; i < 20; i++) {
    if (MoveFileExW(fresh.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
      return DbUpdate::Updated;
    Sleep(250);
  }
  DeleteFileW(fresh.c_str());
  detail = file;
  return DbUpdate::Write;
}
