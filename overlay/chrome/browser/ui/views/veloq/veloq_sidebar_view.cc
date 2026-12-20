// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/ui/views/veloq/veloq_sidebar_view.h"

#include "base/functional/bind.h"
#include "chrome/app/chrome_command_ids.h"
#include "chrome/app/vector_icons/vector_icons.h"
#include "chrome/browser/ui/browser_commands.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/color/chrome_color_id.h"
#include "chrome/browser/ui/views/veloq/veloq_theme_constants.h"
#include "components/vector_icons/vector_icons.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/color/color_provider.h"
#include "ui/gfx/color_utils.h"
#include "ui/views/background.h"
#include "ui/views/border.h"
#include "ui/views/controls/button/image_button.h"
#include "ui/views/controls/button/image_button_factory.h"
#include "ui/views/controls/highlight_path_generator.h"
#include "ui/views/layout/box_layout.h"

namespace veloq {

VeloqSidebarView::VeloqSidebarView(BrowserWindowInterface* browser) {
  ai_dock_button_ = nullptr;
  clip_vault_button_ = nullptr;

  auto* layout = SetLayoutManager(std::make_unique<views::BoxLayout>(
      views::BoxLayout::Orientation::kVertical, gfx::Insets::VH(kRailInset, 0),
      kRailSpacing));
  layout->set_cross_axis_alignment(
      views::BoxLayout::CrossAxisAlignment::kCenter);

  const auto add = [&](int command, const gfx::VectorIcon& icon,
                       const char16_t* name) {
    auto button = views::CreateVectorToggleImageButton(
        base::BindRepeating([](base::WeakPtr<BrowserWindowInterface> owner, int id) {
          if (owner) {
            chrome::ExecuteCommand(owner.get(), id);
          }
        }, browser->GetWeakPtr(), command));
    views::SetImageFromVectorIconWithColor(
        button.get(), icon, 20,
        views::IconColors(kColorToolbarButtonIcon,
                          kColorToolbarButtonIconDisabled));
    views::SetToggledImageFromVectorIconWithColor(
        button.get(), icon, 20,
        views::IconColors(ui::kColorFocusableBorderFocused,
                          kColorToolbarButtonIconDisabled));
    button->SetPreferredSize(gfx::Size(kRailButtonSize, kRailButtonSize));
    button->SetAccessibleName(name);
    button->SetTooltipText(name);
    button->SetFocusBehavior(FocusBehavior::ALWAYS);
    views::InstallPillHighlightPathGenerator(button.get());
    return AddChildView(std::move(button));
  };

  // Core Edge-style utilities only (bloat removed).
  split_view_button_ =
      add(IDC_VELOQ_SPLIT, kSplitSceneIcon, u"Split View (Alt+Shift+S)");

  auto* spacer = AddChildView(std::make_unique<views::View>());
  layout->SetFlexForView(spacer, 1);

  add(IDC_SHOW_DOWNLOADS, vector_icons::kDownloadIcon, u"Downloads (Ctrl+J)");
  add(IDC_SHOW_HISTORY, vector_icons::kHistoryIcon, u"History (Ctrl+H)");
  add(IDC_OPTIONS, vector_icons::kSettingsIcon, u"Settings");
  add(IDC_VELOQ_SIDEBAR, kDockToLeftIcon, u"Hide sidebar (Alt+Shift+B)");
}

VeloqSidebarView::~VeloqSidebarView() = default;

void VeloqSidebarView::OnThemeChanged() {
  views::View::OnThemeChanged();
  if (!GetColorProvider()) {
    return;
  }
  SetBackground(views::CreateSolidBackground(kColorToolbar));
  SetBorder(views::CreateSolidSidedBorder(gfx::Insets::TLBR(0, 0, 0, 1),
                                          kColorToolbarSeparator));
}

void VeloqSidebarView::SetAiDockActive(bool active) {
  if (ai_dock_button_) {
    ai_dock_button_->SetToggled(active);
  }
}

void VeloqSidebarView::SetClipVaultActive(bool active) {
  if (clip_vault_button_) {
    clip_vault_button_->SetToggled(active);
  }
}

void VeloqSidebarView::SetSplitViewActive(bool active) {
  if (split_view_button_) {
    split_view_button_->SetToggled(active);
  }
}

BEGIN_METADATA(VeloqSidebarView)
END_METADATA

}  // namespace veloq