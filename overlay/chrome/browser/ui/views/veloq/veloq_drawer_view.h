// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_VELOQ_VELOQ_DRAWER_VIEW_H_
#define CHROME_BROWSER_UI_VIEWS_VELOQ_VELOQ_DRAWER_VIEW_H_

#include <memory>

#include "base/memory/raw_ptr.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/views/view.h"
#include "url/gurl.h"

class BrowserWindowInterface;

namespace views {
class LabelButton;
class WebView;
}  // namespace views

namespace veloq {

class VeloqDrawerView : public views::View {
 public:
  METADATA_HEADER(VeloqDrawerView, views::View)

 public:

  enum class SurfaceType {
    kNone,
    kClipVault,
    kAiDock,
  };

  explicit VeloqDrawerView(BrowserWindowInterface* browser);
  VeloqDrawerView(const VeloqDrawerView&) = delete;
  VeloqDrawerView& operator=(const VeloqDrawerView&) = delete;
  ~VeloqDrawerView() override;

  void ToggleSurface(SurfaceType type);
  void ShowSurface(SurfaceType type, const GURL& ai_url = GURL());
  void Close();
  bool IsSurfaceOpen() const;
  SurfaceType active_surface() const { return active_surface_; }

  // views::View:
  void Layout(PassKey) override;

 private:
  void UpdateHeader();

  raw_ptr<BrowserWindowInterface> browser_;
  raw_ptr<views::View> header_ = nullptr;
  raw_ptr<views::LabelButton> title_button_ = nullptr;
  raw_ptr<views::LabelButton> close_button_ = nullptr;
  raw_ptr<views::WebView> web_view_ = nullptr;
  SurfaceType active_surface_ = SurfaceType::kNone;
};

}  // namespace veloq

#endif  // CHROME_BROWSER_UI_VIEWS_VELOQ_VELOQ_DRAWER_VIEW_H_
