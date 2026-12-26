// SPDX-License-Identifier: GPL-3.0-or-later
// DriveToolbox - drive information and S.M.A.R.T. status
// Copyright (c) 2026 Markus Debus
//
// Opens links and reports. DriveToolbox runs as administrator, but the browser should not. So the
// desktop is asked to open it: it belongs to the user and has normal rights.

#include <windows.h>
#include <shlobj.h>
#include <exdisp.h>
#include <shldisp.h>
#include <shlwapi.h>
#include "util.h"

template <class T> struct Com {
  T * p = nullptr;
  ~Com() { if (p) p->Release(); }
  T * operator->() const { return p; }
};

static bool open_from_desktop(const std::wstring & what)
{
  Com<IShellWindows> windows;
  if (FAILED(CoCreateInstance(CLSID_ShellWindows, nullptr, CLSCTX_LOCAL_SERVER, IID_IShellWindows, (void **)&windows.p)))
    return false;
  VARIANT where, empty;
  VariantInit(&where);
  VariantInit(&empty);
  where.vt = VT_I4;
  where.lVal = CSIDL_DESKTOP;
  long hwnd = 0;
  Com<IDispatch> desktop;
  if (windows->FindWindowSW(&where, &empty, SWC_DESKTOP, &hwnd, SWFO_NEEDDISPATCH, &desktop.p) != S_OK || !desktop.p)
    return false;
  Com<IServiceProvider> services;
  Com<IShellBrowser> browser;
  Com<IShellView> view;
  Com<IDispatch> background, app;
  Com<IShellFolderViewDual> folder;
  Com<IShellDispatch2> shell;
  if (FAILED(desktop->QueryInterface(IID_IServiceProvider, (void **)&services.p)) ||
      FAILED(services->QueryService(SID_STopLevelBrowser, IID_IShellBrowser, (void **)&browser.p)) ||
      FAILED(browser->QueryActiveShellView(&view.p)) || !view.p ||
      FAILED(view->GetItemObject(SVGIO_BACKGROUND, IID_IDispatch, (void **)&background.p)) ||
      FAILED(background->QueryInterface(IID_IShellFolderViewDual, (void **)&folder.p)) ||
      FAILED(folder->get_Application(&app.p)) || !app.p ||
      FAILED(app->QueryInterface(IID_IShellDispatch2, (void **)&shell.p)))
    return false;
  DWORD pid = 0;                                   // let the other process bring its window to the front
  GetWindowThreadProcessId(GetShellWindow(), &pid);
  AllowSetForegroundWindow(pid);
  BSTR file = SysAllocString(what.c_str());
  HRESULT hr = file ? shell->ShellExecute(file, empty, empty, empty, empty) : E_OUTOFMEMORY;
  SysFreeString(file);
  return SUCCEEDED(hr);
}

void open_for_user(HWND owner, const std::wstring & what)
{
  HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
  const bool ok = open_from_desktop(what);
  if (SUCCEEDED(init))
    CoUninitialize();
  if (!ok)                                         // no desktop, e.g. another shell
    ShellExecuteW(owner, L"open", what.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}
