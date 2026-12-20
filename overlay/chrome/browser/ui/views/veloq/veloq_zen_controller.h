// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_VELOQ_VELOQ_ZEN_CONTROLLER_H_
#define CHROME_BROWSER_UI_VIEWS_VELOQ_VELOQ_ZEN_CONTROLLER_H_

#include "base/memory/raw_ptr.h"
#include "base/scoped_observation.h"
#include "ui/aura/window.h"
#include "ui/aura/window_observer.h"
#include "ui/events/event_handler.h"

class BrowserView;

namespace gfx {
class Point;
}  // namespace gfx

namespace veloq {

class VeloqZenController : public ui::EventHandler, public aura::WindowObserver {
 public:
  explicit VeloqZenController(BrowserView* browser_view);
  VeloqZenController(const VeloqZenController&) = delete;
  VeloqZenController& operator=(const VeloqZenController&) = delete;
  ~VeloqZenController() override;

  void AttachToWindow(aura::Window* window);
  void DetachFromWindow();
  void Toggle();
  bool IsActive() const { return zen_active_; }
  bool IsPeeking() const { return peek_active_; }
  bool ShouldShowTopChrome() const { return !zen_active_ || peek_active_; }
  bool ShouldShowSidebar() const { return !zen_active_ || peek_active_; }

  // ui::EventHandler:
  void OnMouseEvent(ui::MouseEvent* event) override;

 private:
  void OnWindowDestroying(aura::Window* window) override;
  void SetPeekActive(bool active);
  void UpdateChromeVisibility();
  bool IsPointInPeekZone(const gfx::Point& point_in_browser) const;
  bool IsPointPastPeekThreshold(const gfx::Point& point_in_browser) const;

  raw_ptr<BrowserView> browser_view_;
  base::ScopedObservation<aura::Window, aura::WindowObserver> window_observation_{this};
  bool zen_active_ = false;
  bool peek_active_ = false;
};

}  // namespace veloq

#endif  // CHROME_BROWSER_UI_VIEWS_VELOQ_VELOQ_ZEN_CONTROLLER_H_
