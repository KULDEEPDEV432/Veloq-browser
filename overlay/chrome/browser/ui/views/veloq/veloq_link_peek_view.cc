// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/ui/views/veloq/veloq_link_peek_view.h"

#include <algorithm>
#include <memory>

#include "base/strings/utf_string_conversions.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser_tabstrip.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/veloq/veloq_theme_constants.h"
#include "ui/base/page_transition_types.h"
#include "ui/events/keycodes/keyboard_codes.h"
#include "ui/gfx/geometry/insets.h"
#include "ui/views/background.h"
#include "ui/views/border.h"
#include "ui/views/controls/button/label_button.h"
#include "ui/views/controls/webview/webview.h"
#include "ui/views/layout/box_layout.h"
#include "ui/views/layout/fill_layout.h"
#include "ui/views/widget/widget.h"

namespace veloq {
namespace {

constexpr float kPeekWidthRatio = 0.72f;
constexpr float kPeekHeightRatio = 0.72f;

}  // namespace

// static
void VeloqLinkPeekView::Show(BrowserView* browser_view, const GURL& url) {
  if (!browser_view || !browser_view->GetWidget() ||
      !url.SchemeIsHTTPOrHTTPS()) {
    return;
  }

  auto delegate = base::WrapUnique(
      new VeloqLinkPeekView(views::WidgetDelegateView::CreatePassKey()));
  VeloqLinkPeekView* delegate_ptr = delegate.get();
  delegate_ptr->Init(browser_view, url);

  views::Widget::InitParams params(
      views::Widget::InitParams::Ownership::NATIVE_WIDGET_OWNS_WIDGET,
      views::Widget::InitParams::Type::TYPE_WINDOW_FRAMELESS);
  params.parent = browser_view->GetWidget()->GetNativeView();
  params.delegate = delegate.release();
  params.activatable = views::Widget::InitParams::Activatable::kYes;
  params.opacity = views::Widget::InitParams::WindowOpacity::kTranslucent;

  const gfx::Rect browser_bounds = browser_view->GetBoundsInScreen();
  const int width =
      std::max(480, static_cast<int>(browser_bounds.width() * kPeekWidthRatio));
  const int height = std::max(
      320, static_cast<int>(browser_bounds.height() * kPeekHeightRatio));
  params.bounds =
      gfx::Rect(browser_bounds.x() + (browser_bounds.width() - width) / 2,
                browser_bounds.y() + (browser_bounds.height() - height) / 2,
                width, height);

  views::Widget* widget = new views::Widget();
  widget->Init(std::move(params));
  auto weak_widget = widget->GetWeakPtr();
  widget->Show();
  if (weak_widget && !weak_widget->IsClosed()) {
    weak_widget->Activate();
  }
}

VeloqLinkPeekView::VeloqLinkPeekView(views::WidgetDelegateView::WdvPassKey)
    : views::WidgetDelegateView(views::WidgetDelegateView::CreatePassKey()) {}

void VeloqLinkPeekView::Init(BrowserView* browser_view, const GURL& url) {
  browser_view_ = browser_view->GetAsWeakPtr();
  url_ = url;

  SetBackground(views::CreateSolidBackground(kSurfaceColor));
  SetBorder(views::CreateRoundedRectBorder(1, 12.0f, kBorderColor));

  auto* layout = SetLayoutManager(std::make_unique<views::BoxLayout>(
      views::BoxLayout::Orientation::kVertical));
  layout->set_cross_axis_alignment(
      views::BoxLayout::CrossAxisAlignment::kStretch);

  auto* header = AddChildView(std::make_unique<views::View>());
  header->SetPreferredSize(gfx::Size(0, 40));
  header->SetBackground(views::CreateSolidBackground(kFrameColor));
  header->SetBorder(views::CreateSolidSidedBorder(gfx::Insets::TLBR(0, 0, 1, 0),
                                                  kBorderColor));
  auto* header_layout =
      header->SetLayoutManager(std::make_unique<views::BoxLayout>(
          views::BoxLayout::Orientation::kHorizontal, gfx::Insets::VH(8, 12),
          8));
  header_layout->set_cross_axis_alignment(
      views::BoxLayout::CrossAxisAlignment::kCenter);

  url_label_ = header->AddChildView(std::make_unique<views::LabelButton>(
      views::Button::PressedCallback(), base::UTF8ToUTF16(url_.spec())));
  url_label_->SetEnabledTextColors(kTextColor);
  url_label_->SetHorizontalAlignment(gfx::ALIGN_LEFT);
  url_label_->SetFocusBehavior(FocusBehavior::NEVER);
  header_layout->SetFlexForView(url_label_, 1);

  auto* open_button = header->AddChildView(std::make_unique<views::LabelButton>(
      base::BindRepeating(&VeloqLinkPeekView::OpenInNewTab,
                          base::Unretained(this)),
      u"Open in New Tab"));
  open_button->SetEnabledTextColors(kAccentColor);

  auto* close_button =
      header->AddChildView(std::make_unique<views::LabelButton>(
          base::BindRepeating(&VeloqLinkPeekView::ClosePeek,
                              base::Unretained(this)),
          u"Close"));
  close_button->SetEnabledTextColors(kIconColor);

  web_view_ = AddChildView(
      std::make_unique<views::WebView>(browser_view_->GetProfile()));
  web_view_->LoadInitialURL(url_);
  layout->SetFlexForView(web_view_, 1);
}

VeloqLinkPeekView::~VeloqLinkPeekView() = default;

bool VeloqLinkPeekView::OnKeyPressed(const ui::KeyEvent& event) {
  if (event.key_code() == ui::VKEY_ESCAPE) {
    ClosePeek();
    return true;
  }
  return views::WidgetDelegateView::OnKeyPressed(event);
}

void VeloqLinkPeekView::WindowClosing() {}

void VeloqLinkPeekView::OpenInNewTab() {
  if (!browser_view_) {
    return;
  }
  chrome::AddSelectedTabWithURL(browser_view_->browser(), url_,
                                ui::PAGE_TRANSITION_LINK);
  ClosePeek();
}

void VeloqLinkPeekView::ClosePeek() {
  if (GetWidget() && !GetWidget()->IsClosed()) {
    GetWidget()->Close();
  }
}

}  // namespace veloq
