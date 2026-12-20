// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/ui/views/veloq/veloq_win_backdrop.h"

#if BUILDFLAG(IS_WIN)

#include <dwmapi.h>

#include "base/check.h"

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWCP_ROUND
#define DWMWCP_ROUND 2
#endif
#ifndef DWMWA_SYSTEMBACKDROP_TYPE
#define DWMWA_SYSTEMBACKDROP_TYPE 38
#endif
#ifndef DWMSBT_MAINWINDOW
#define DWMSBT_MAINWINDOW 2
#endif
#ifndef DWMSBT_TABBEDWINDOW
#define DWMSBT_TABBEDWINDOW 4
#endif

namespace veloq {
namespace {

bool SetDwmAttribute(HWND hwnd,
                     DWORD attribute,
                     const void* value,
                     DWORD value_size) {
  return SUCCEEDED(
      ::DwmSetWindowAttribute(hwnd, attribute, value, value_size));
}

}  // namespace

void ApplyBrowserBackdrop(HWND hwnd) {
  DCHECK(hwnd);

  // Use Light Mica Alt (Microsoft Edge Windows 11 glass titlebar backdrop).
  const BOOL light_mode = FALSE;
  SetDwmAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &light_mode,
                  sizeof(light_mode));

  const DWORD rounded_corners = DWMWCP_ROUND;
  SetDwmAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &rounded_corners,
                  sizeof(rounded_corners));

  const DWORD tabbed_window = DWMSBT_TABBEDWINDOW;
  if (!SetDwmAttribute(hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &tabbed_window,
                       sizeof(tabbed_window))) {
    const DWORD main_window = DWMSBT_MAINWINDOW;
    SetDwmAttribute(hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &main_window,
                    sizeof(main_window));
  }
}

}  // namespace veloq

#endif  // BUILDFLAG(IS_WIN)