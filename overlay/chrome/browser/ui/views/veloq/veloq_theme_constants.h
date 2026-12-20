// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_VELOQ_VELOQ_THEME_CONSTANTS_H_
#define CHROME_BROWSER_UI_VIEWS_VELOQ_VELOQ_THEME_CONSTANTS_H_

#include "third_party/skia/include/core/SkColor.h"

namespace veloq {

// Layout constants for the Veloq native browser shell.
inline constexpr int kSidebarWidth = 48;
inline constexpr int kViewportCornerRadius = 0;
inline constexpr int kViewportInset = 0;
inline constexpr int kRailButtonSize = 36;
inline constexpr int kRailSpacing = 4;
inline constexpr int kRailInset = 6;
inline constexpr int kRailDividerWidth = 1;
inline constexpr int kRailIndicatorWidth = 3;
inline constexpr int kRailIndicatorHeight = 20;
inline constexpr float kRailCornerRadius = 8.0f;
inline constexpr float kRailIconStrokeWidth = 1.6f;

// Calm neutral Fluent palette.
inline constexpr SkColor kFrameColor = SkColorSetRGB(0x18, 0x18, 0x1B);
inline constexpr SkColor kSurfaceColor = SkColorSetRGB(0x22, 0x22, 0x26);
inline constexpr SkColor kBorderColor =
    SkColorSetARGB(0x14, 0xFF, 0xFF, 0xFF);
inline constexpr SkColor kAccentColor = SkColorSetRGB(0x4F, 0x8C, 0xFF);
inline constexpr SkColor kHoverColor =
    SkColorSetARGB(0x14, 0xFF, 0xFF, 0xFF);
inline constexpr SkColor kActiveColor =
    SkColorSetARGB(0x20, 0x4F, 0x8C, 0xFF);
inline constexpr SkColor kPressedColor =
    SkColorSetARGB(0x2E, 0x4F, 0x8C, 0xFF);
inline constexpr SkColor kIconColor = SkColorSetRGB(0xD6, 0xD6, 0xDA);
inline constexpr SkColor kTextColor = SkColorSetRGB(0xF3, 0xF3, 0xF5);

}  // namespace veloq

#endif  // CHROME_BROWSER_UI_VIEWS_VELOQ_VELOQ_THEME_CONSTANTS_H_
