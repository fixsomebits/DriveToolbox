// SPDX-License-Identifier: GPL-3.0-or-later
// DriveToolbox - drive information and S.M.A.R.T. status
// Copyright (c) 2026 Markus Debus
//
// User interface languages.

#pragma once

#include <string>

enum Lang { L_DE, L_EN, L_FR, L_ES, L_IT, L_NL, L_PL, L_COUNT };

enum StrId {
  S_APPDESC,
  // Buttons and menus
  S_REFRESH, S_SAVE, S_SELFTEST, S_LANGUAGE, S_ABOUT,
  S_SAVE_HTML, S_SAVE_TEXT, S_SAVE_JSON, S_SAVE_CSV,
  S_ST_SHORT, S_ST_LONG, S_ST_ABORT,
  S_LANG_AUTO,
  // Health
  S_H_GOOD, S_H_CAUTION, S_H_BAD, S_H_UNKNOWN,
  // Status bar
  S_STAT_SCAN, S_STAT_READ, S_STAT_FOUND, S_STAT_NONE, S_STAT_SCANFAIL, S_STAT_NOSMARTCTL, S_STAT_DEMO,
  S_READING,
  // Summary
  S_MODEL, S_SERIAL, S_FIRMWARE, S_INTERFACE, S_CAPACITY, S_DEVICE, S_FAMILY,
  S_T_TEMP, S_T_HOURS, S_T_CYCLES, S_T_WRITTEN, S_T_READ, S_T_LIFE, S_T_SPARE,
  S_YEARS, S_NA, S_FINDINGS, S_NO_FINDINGS, S_NO_DRIVE, S_LIFE_LEFT,
  // Findings
  S_R_SMART_FAILED, S_R_SMART_NA, S_R_ATTR_NOW, S_R_ATTR_PAST,
  S_R_REALLOC, S_R_PENDING, S_R_UNCORR, S_R_SPARE_LOW, S_R_WEAR_HIGH, S_R_WEAR_OVER,
  S_R_NVME_CRIT, S_CW_SPARE, S_CW_TEMP, S_CW_RELIAB, S_CW_RO, S_CW_VMB, S_CW_PMR,
  S_R_MEDIA_ERR, S_R_ST_FAILED, S_R_TEMP_HIGH, S_R_CRC, S_R_ERRLOG, S_R_READ_FAILED,
  // Tabs and columns
  S_TAB_ATTR, S_TAB_SELFTEST, S_TAB_ERRLOG, S_TAB_DETAILS, S_TAB_RAW,
  S_C_ID, S_C_ATTR, S_C_VALUE, S_C_WORST, S_C_THRESH, S_C_RAW, S_C_STATUS,
  S_C_PROPERTY, S_C_NUM, S_C_TYPE, S_C_REMAIN, S_C_HOURS, S_C_LBA, S_C_COUNT, S_C_DESC,
  S_ATTR_OK, S_FAILING_NOW, S_FAILED_PAST,
  // Self-test
  S_ST_RUNNING, S_ST_STARTED, S_ST_ABORTED, S_ST_START_FAILED, S_ST_DONE,
  S_ST_ASK_SHORT, S_ST_ASK_LONG, S_ST_CONFIRM, S_ST_CONFIRM_TIME, S_ST_NOT_SUPPORTED, S_ST_NO_RUNNING, S_ST_NONE_LOGGED,
  S_ERRLOG_EMPTY,
  // Export
  S_EXPORT_OK, S_EXPORT_FAIL, S_REPORT_TITLE, S_REPORT_COMPUTER, S_REPORT_DATE,
  S_REPORT_CREATED_WITH,
  // About
  S_AB_VERSION, S_AB_USES, S_AB_LICENSE, S_AB_SMARTCTL,
  // Details
  S_D_SECTOR, S_D_ROTATION, S_D_FORMFACTOR, S_D_TRIM, S_D_WCACHE, S_D_SECURITY, S_D_SMART_EN,
  S_D_STANDARD, S_D_PCIVENDOR, S_D_NAMESPACES, S_D_FWSLOTS, S_D_TEMP_THRESH, S_D_SMARTCTL_VER,
  S_D_EXIT, S_D_FORMAT_CAPS, S_D_SANITIZE_CAPS, S_D_OPT_CMDS, S_YES, S_NO, S_SSD_NOROT, S_D_LBA_SIZE,
  S_DEMO_NO_ACTION, S_BUSY,
  S_RAW_LOADING, S_EXPORT_PENDING, S_STAT_DETAILS, S_SPLASH_READ,
  // Disk number as in the Disk Management of Windows
  S_DISK, S_SMARTCTL_NAME, S_ST_STARTING,
  // Drive database
  S_DB_MENU, S_DB_ASK, S_DB_RUNNING, S_DB_UPDATED, S_DB_CURRENT,
  S_DB_E_DOWNLOAD, S_DB_E_SIGNATURE, S_DB_E_REJECTED, S_DB_E_WRITE, S_AB_DB,
  S_COUNT
};

void set_language(int lang);       // L_* or -1 for automatic
int  get_language_setting();       // -1 = automatic
int  current_language();
const wchar_t * tr(StrId id);
const wchar_t * lang_name(int lang); // native name
const char * lang_code();            // of the current language, e.g. "de"
wchar_t thousands_sep();
wchar_t decimal_sep();
