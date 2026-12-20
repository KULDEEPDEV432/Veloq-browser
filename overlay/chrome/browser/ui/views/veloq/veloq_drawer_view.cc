// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/ui/views/veloq/veloq_drawer_view.h"

#include <memory>
#include <utility>

#include "base/check.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/webui/webui_embedding_context.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/color/chrome_color_id.h"
#include "ui/gfx/geometry/insets.h"
#include "ui/views/background.h"
#include "ui/views/border.h"
#include "ui/views/controls/button/label_button.h"
#include "ui/views/controls/webview/webview.h"
#include "ui/views/layout/box_layout.h"
#include "ui/views/layout/fill_layout.h"
#include "ui/views/view.h"
#include "url/gurl.h"

#include "ui/base/metadata/metadata_impl_macros.h"

namespace veloq {

VeloqDrawerView::VeloqDrawerView(BrowserWindowInterface* browser)
    : browser_(browser) {
  CHECK(browser_);

  SetVisible(false);
  SetBackground(views::CreateSolidBackground(kColorToolbar));
  SetBorder(views::CreateSolidSidedBorder(
      gfx::Insets::TLBR(0, 1, 0, 0), kColorToolbarSeparator));

  auto* layout = SetLayoutManager(std::make_unique<views::BoxLayout>(
      views::BoxLayout::Orientation::kVertical));
  layout->set_main_axis_alignment(views::BoxLayout::MainAxisAlignment::kStart);
  layout->set_cross_axis_alignment(
      views::BoxLayout::CrossAxisAlignment::kStretch);

  header_ = AddChildView(std::make_unique<views::View>());
  header_->SetPreferredSize(gfx::Size(0, 44));
  header_->SetBackground(views::CreateSolidBackground(kColorToolbar));
  header_->SetBorder(views::CreateSolidSidedBorder(
      gfx::Insets::TLBR(0, 0, 1, 0), kColorToolbarSeparator));
  auto* header_layout =
      header_->SetLayoutManager(std::make_unique<views::BoxLayout>(
          views::BoxLayout::Orientation::kHorizontal,
          gfx::Insets::VH(8, 12), 8));
  header_layout->set_cross_axis_alignment(
      views::BoxLayout::CrossAxisAlignment::kCenter);

  title_button_ =
      header_->AddChildView(
          std::make_unique<views::LabelButton>(views::Button::PressedCallback(), u"Veloq"));
  title_button_->SetEnabledTextColors(kColorToolbarText);
  title_button_->SetHorizontalAlignment(gfx::ALIGN_LEFT);
  title_button_->SetFocusBehavior(FocusBehavior::NEVER);
  header_layout->SetFlexForView(title_button_, 1);

  close_button_ =
      header_->AddChildView(
          std::make_unique<views::LabelButton>(
              base::BindRepeating(&VeloqDrawerView::Close, base::Unretained(this)),
              u"×"));
  close_button_->SetEnabledTextColors(kColorToolbarButtonIcon);
  close_button_->SetTooltipText(u"Close drawer");

  web_view_ = AddChildView(std::make_unique<views::WebView>(browser_->GetProfile()));
  layout->SetFlexForView(web_view_, 1);
}

VeloqDrawerView::~VeloqDrawerView() = default;

void VeloqDrawerView::ToggleSurface(SurfaceType type) {
  if (active_surface_ == type && GetVisible()) {
    Close();
    return;
  }
  ShowSurface(type);
}

void VeloqDrawerView::ShowSurface(SurfaceType type, const GURL& ai_url) {
  GURL url;
  switch (type) {
    case SurfaceType::kClipVault:
      url = GURL("chrome://veloq-clipvault");
      break;
    case SurfaceType::kAiDock:
      url = ai_url.is_empty() ? GURL("https://www.google.com/search?udm=50") : ai_url;
      break;
    case SurfaceType::kNone:
      Close();
      return;
  }

  active_surface_ = type;
  UpdateHeader();
  webui::SetBrowserWindowInterface(web_view_->GetWebContents(url), browser_);
  web_view_->LoadInitialURL(url);
  SetVisible(true);
  InvalidateLayout();
}

void VeloqDrawerView::Close() {
  active_surface_ = SurfaceType::kNone;
  SetVisible(false);
  InvalidateLayout();
}

bool VeloqDrawerView::IsSurfaceOpen() const {
  return active_surface_ != SurfaceType::kNone;
}

void VeloqDrawerView::Layout(PassKey) {
  LayoutSuperclass<views::View>(this);
}

void VeloqDrawerView::UpdateHeader() {
  switch (active_surface_) {
    case SurfaceType::kClipVault:
      title_button_->SetText(u"ClipVault");
      break;
    case SurfaceType::kAiDock:
      title_button_->SetText(u"AI Copilot");
      break;
    case SurfaceType::kNone:
      title_button_->SetText(u"Veloq");
      break;
  }
}

}  // namespace veloq

namespace veloq {
BEGIN_METADATA(VeloqDrawerView)
END_METADATA
}  // namespace veloq
