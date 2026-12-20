// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/ui/views/veloq/veloq_split_controller.h"

#include <memory>

#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/veloq/veloq_theme_constants.h"
#include <algorithm>

#include "ui/gfx/geometry/rect.h"
#include "ui/views/background.h"
#include "ui/views/border.h"
#include "ui/views/view.h"

namespace veloq {
namespace {

constexpr int kDropZoneWidth = 24;
constexpr int kDropIndicatorInset = 8;

}  // namespace

VeloqSplitController::VeloqSplitController(BrowserView* browser_view)
    : browser_view_(browser_view) {
  auto overlay = std::make_unique<views::View>();
  overlay->SetVisible(false);
  overlay->SetBackground(views::CreateSolidBackground(
      SkColorSetARGB(0x30, 0x4F, 0x8C, 0xFF)));
  overlay->SetBorder(views::CreateSolidBorder(2, kAccentColor));
  overlay_view_ = browser_view_->AddChildView(std::move(overlay));
}

VeloqSplitController::~VeloqSplitController() = default;

void VeloqSplitController::ToggleSplitView(bool enabled) {
  if (!browser_view_) {
    return;
  }
  browser_view_->VeloqSplitViewToggled(enabled);
}

void VeloqSplitController::UpdateDropIndicator(
    bool dragging,
    const gfx::Point& point_in_browser) {
  if (!dragging) {
    SetDropSide(DropSide::kNone);
    return;
  }
  SetDropSide(GetDropSide(point_in_browser));
}

VeloqSplitController::DropSide VeloqSplitController::GetDropSide(
    const gfx::Point& point_in_browser) const {
  if (!browser_view_ || browser_view_->width() <= 0) {
    return DropSide::kNone;
  }
  if (point_in_browser.x() <= kDropZoneWidth) {
    return DropSide::kLeft;
  }
  if (point_in_browser.x() >= browser_view_->width() - kDropZoneWidth) {
    return DropSide::kRight;
  }
  return DropSide::kNone;
}

void VeloqSplitController::SetDropSide(DropSide side) {
  if (!overlay_view_) {
    return;
  }
  if (drop_side_ == side) {
    return;
  }
  drop_side_ = side;
  if (side == DropSide::kNone) {
    overlay_view_->SetVisible(false);
    return;
  }

  const int y = kDropIndicatorInset;
  const int height =
      std::max(0, browser_view_->height() - (kDropIndicatorInset * 2));
  const int width = 120;
  const int x = side == DropSide::kLeft
                    ? kDropIndicatorInset
                    : std::max(0, browser_view_->width() - width -
                                      kDropIndicatorInset);
  overlay_view_->SetBounds(x, y, width, height);
  overlay_view_->SetVisible(true);
}

}  // namespace veloq
