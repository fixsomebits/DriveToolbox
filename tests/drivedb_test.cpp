// SPDX-License-Identifier: GPL-3.0-or-later
// Signature check of the drive database. Usage: drivedb_test <drivedb.h> <drivedb.h.asc>
#include <cstdio>
#include <fstream>
#include <sstream>
#include "../src/drivedb.h"

static std::string load(const char * f) { std::ifstream i(f, std::ios::binary); std::stringstream s; s << i.rdbuf(); return s.str(); }

int main(int argc, char ** argv)
{
  if (argc != 3) return 2;
  const std::string db = load(argv[1]), asc = load(argv[2]);
  int bad = 0;
  auto check = [&](const char * what, bool got, bool want) { if (got != want) { printf("FAILED: %s\n", what); bad++; } };
  check("genuine", drivedb_signature_ok(db, asc), true);
  std::string crlf;
  for (char c : asc) { if (c == '\n') crlf += '\r'; crlf += c; }
  check("signature with CR LF", drivedb_signature_ok(db, crlf), true);
  for (size_t p : { (size_t)0, db.size() / 2, db.size() - 1 }) { std::string x = db; x[p] ^= 1; check("changed database", drivedb_signature_ok(x, asc), false); }
  check("longer database", drivedb_signature_ok(db + "\n", asc), false);
  check("empty database", drivedb_signature_ok("", asc), false);
  check("no signature", drivedb_signature_ok(db, ""), false);
  // Damage every character of the signature once. Only what is not covered by it may survive:
  // the armor, the hints for finding the key, the checksum
  size_t start = asc.find("\n\n") + 2, survived = 0;
  for (size_t p = start; p < asc.size(); p++) {
    std::string x = asc; x[p] = x[p] == 'A' ? 'B' : 'A';
    if (drivedb_signature_ok(db, x)) survived++;
    drivedb_signature_ok(db, asc.substr(0, p));           // must not crash
  }
  printf("%zu of %zu damaged signatures accepted (bytes that are not signed)\n", survived, asc.size() - start);
  check("damaged signature", survived < 60, true);
  puts(bad ? "FAILED" : "drivedb_test: all passed");
  return bad != 0;
}
