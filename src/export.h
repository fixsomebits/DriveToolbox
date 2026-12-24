// SPDX-License-Identifier: GPL-3.0-or-later
// DriveToolbox - drive information and S.M.A.R.T. status
// Copyright (c) 2026 Markus Debus

#pragma once

#include <string>
#include <vector>
#include "drive.h"

enum class ExportFormat { Html, Text, Json, Csv };

bool export_drives(ExportFormat f, const std::wstring & path,
                   const std::vector<const Drive *> & drives, std::wstring & err);

std::wstring health_text(Health h);
