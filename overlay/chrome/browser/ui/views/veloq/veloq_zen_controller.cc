// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/ui/views/veloq/veloq_zen_controller.h"

#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/frame/top_container_view.h"
#include "ui/aura/window.h"
#include "ui/events/event.h"
#include "ui/events/types/event_type.h"
#include "ui/gfx/geometry/point.h"
#include "ui/views/widget/widget.h"

namespace veloq {
namespace {

constexpr int kEdgePeekZonePx = 8;
constexpr int kEdgePeekThresholdPx = 72;

}  // namespace

VeloqZenController::VeloqZenController(BrowserView* browser_view)
    : browser_view_(browser_view) {}

VeloqZenController::~VeloqZenController() {
  DetachFromWindow();
}

void VeloqZenController::AttachToWindow(aura::Window* window) {
  DetachFromWindow();
  if (window) {
    window_observation_.Observe(window);
    window->AddPreTargetHandler(this);
  }
}

void VeloqZenController::DetachFromWindow() {
  if (auto* window = window_observation_.GetSource()) {
    window->RemovePreTargetHandler(this);
    window_observation_.Reset();
  }
}

void VeloqZenController::OnWindowDestroying(aura::Window* window) {
  DetachFromWindow();
}

void VeloqZenController::Toggle() {
  zen_active_ = !zen_active_;
  peek_active_ = false;
  UpdateChromeVisibility();
}

void VeloqZenController::OnMouseEvent(ui::MouseEvent* event) {
  if (!zen_active_ || !event || !browser_view_) {
    return;
  }
  if (event->type() != ui::EventType::kMouseMoved &&
      event->type() != ui::EventType::kMouseDragged) {
    return;
  }

  gfx::Point point = event->location();
  views::View::ConvertPointFromWidget(browser_view_, &point);

  if (!peek_active_ && IsPointInPeekZone(point)) {
    SetPeekActive(true);
    return;
  }
  if (peek_active_ && IsPointPastPeekThreshold(point)) {
    SetPeekActive(false);
  }
}

void VeloqZenController::SetPeekActive(bool active) {
  if (peek_active_ == active) {
    return;
  }
  peek_active_ = active;
  UpdateChromeVisibility();
}

void VeloqZenController::UpdateChromeVisibility() {
  if (!browser_view_) {
    return;
  }
  if (auto* top_container = browser_view_->top_container()) {
    top_container->SetVisible(ShouldShowTopChrome());
  }
  browser_view_->InvalidateLayout();
}

bool VeloqZenController::IsPointInPeekZone(
    const gfx::Point& point_in_browser) const {
  return point_in_browser.y() <= kEdgePeekZonePx ||
         point_in_browser.x() <= kEdgePeekZonePx;
}

bool VeloqZenController::IsPointPastPeekThreshold(
    const gfx::Point& point_in_browser) const {
  return point_in_browser.y() > kEdgePeekThresholdPx &&
         point_in_browser.x() > kEdgePeekThresholdPx;
}

}  // namespace veloq
