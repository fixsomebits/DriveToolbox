// SPDX-License-Identifier: GPL-3.0-or-later
// DriveToolbox - drive information and S.M.A.R.T. status
// Copyright (c) 2026 Markus Debus
//
// Update of the smartmontools drive database (drivedb.h next to smartctl.exe).

#pragma once

#include <string>

enum class DbUpdate {
  Updated,        // a newer database has been installed
  Current,        // the installed one is up to date
  Download,       // no connection, or the server does not have the file
  Signature,      // the file is not what the smartmontools project has signed
  Rejected,       // smartctl does not understand it
  Write           // it could not be saved
};

// Version of a database file, e.g. "8.0/6366 2026-11-29"; empty if there is none
std::wstring drivedb_version(const std::wstring & file);
// The database that this smartctl uses
std::wstring drivedb_file(const std::wstring & smartctl);

// Download, check signature and syntax, install. Takes seconds, so call it from a thread
DbUpdate update_drivedb(const std::wstring & smartctl, std::wstring & detail);

// Checks a detached OpenPGP signature (ASCII armor) of the smartmontools project
bool drivedb_signature_ok(const std::string & data, const std::string & asc);
