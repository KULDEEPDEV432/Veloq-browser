// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_VELOQ_VELOQ_SPLIT_CONTROLLER_H_
#define CHROME_BROWSER_UI_VIEWS_VELOQ_VELOQ_SPLIT_CONTROLLER_H_

#include "base/memory/raw_ptr.h"
#include "ui/gfx/geometry/point.h"

class BrowserView;

namespace views {
class View;
}  // namespace views

namespace veloq {

class VeloqSplitController {
 public:
  explicit VeloqSplitController(BrowserView* browser_view);
  VeloqSplitController(const VeloqSplitController&) = delete;
  VeloqSplitController& operator=(const VeloqSplitController&) = delete;
  ~VeloqSplitController();

  void ToggleSplitView(bool enabled);
  void UpdateDropIndicator(bool dragging, const gfx::Point& point_in_browser);
  views::View* overlay_view() const { return overlay_view_; }

 private:
  enum class DropSide { kNone, kLeft, kRight };

  DropSide GetDropSide(const gfx::Point& point_in_browser) const;
  void SetDropSide(DropSide side);

  raw_ptr<BrowserView> browser_view_;
  raw_ptr<views::View> overlay_view_ = nullptr;
  DropSide drop_side_ = DropSide::kNone;
};

}  // namespace veloq

#endif  // CHROME_BROWSER_UI_VIEWS_VELOQ_VELOQ_SPLIT_CONTROLLER_H_
