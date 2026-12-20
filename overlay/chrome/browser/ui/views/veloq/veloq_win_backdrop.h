// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_VELOQ_VELOQ_WIN_BACKDROP_H_
#define CHROME_BROWSER_UI_VIEWS_VELOQ_VELOQ_WIN_BACKDROP_H_

#include "build/build_config.h"

#if BUILDFLAG(IS_WIN)

#include <windows.h>

namespace veloq {

// Applies the Veloq dark frame, rounded corners, and Windows 11 Mica backdrop
// to a browser HWND. Unsupported DWM attributes are ignored so older Windows
// builds keep the native frame without runtime feature hacks.
void ApplyBrowserBackdrop(HWND hwnd);

}  // namespace veloq

#endif  // BUILDFLAG(IS_WIN)

#endif  // CHROME_BROWSER_UI_VIEWS_VELOQ_VELOQ_WIN_BACKDROP_H_
