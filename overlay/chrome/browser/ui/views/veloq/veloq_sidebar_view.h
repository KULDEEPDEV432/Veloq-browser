// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_VELOQ_VELOQ_SIDEBAR_VIEW_H_
#define CHROME_BROWSER_UI_VIEWS_VELOQ_VELOQ_SIDEBAR_VIEW_H_

#include "base/memory/raw_ptr.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/views/view.h"

class BrowserWindowInterface;
namespace views {
class ToggleImageButton;
}

namespace veloq {

class VeloqSidebarView : public views::View {
  METADATA_HEADER(VeloqSidebarView, views::View)
 public:
  explicit VeloqSidebarView(BrowserWindowInterface* browser);
  ~VeloqSidebarView() override;
  void OnThemeChanged() override;
  void SetAiDockActive(bool active);
  void SetClipVaultActive(bool active);
  void SetSplitViewActive(bool active);

 private:
  raw_ptr<views::ToggleImageButton> ai_dock_button_ = nullptr;
  raw_ptr<views::ToggleImageButton> clip_vault_button_ = nullptr;
  raw_ptr<views::ToggleImageButton> split_view_button_ = nullptr;
};

}  // namespace veloq

#endif  // CHROME_BROWSER_UI_VIEWS_VELOQ_VELOQ_SIDEBAR_VIEW_H_
