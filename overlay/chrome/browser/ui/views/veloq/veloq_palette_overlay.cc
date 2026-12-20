// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/ui/views/veloq/veloq_palette_overlay.h"

#include <algorithm>
#include <memory>

#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/webui/webui_embedding_context.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/veloq/veloq_theme_constants.h"
#include "ui/base/accelerators/accelerator.h"
#include "ui/events/keycodes/keyboard_codes.h"
#include "ui/views/background.h"
#include "ui/views/border.h"
#include "ui/views/controls/webview/webview.h"
#include "ui/views/layout/fill_layout.h"
#include "ui/views/widget/widget.h"
#include "url/gurl.h"

namespace veloq {
namespace {

constexpr int kPaletteWidth = 640;
constexpr int kPaletteHeight = 440;
constexpr int kPaletteTopOffset = 96;



}  // namespace

// static
void VeloqPaletteOverlay::CloseIfOpen(BrowserView* browser_view) {
  if (browser_view) {
    if (auto widget = browser_view->veloq_palette_widget_) {
      if (!widget->IsClosed()) {
        widget->Close();
      }
    }
  }
}

// static
void VeloqPaletteOverlay::Show(BrowserView* browser_view) {
  if (!browser_view || !browser_view->GetWidget() ||
      !browser_view->GetProfile()->IsRegularProfile()) {
    return;
  }
  if (auto widget = browser_view->veloq_palette_widget_; widget && !widget->IsClosed()) {
    CloseIfOpen(browser_view);
    return;
  }

  auto delegate = base::WrapUnique(
      new VeloqPaletteOverlay(views::WidgetDelegateView::CreatePassKey()));
  VeloqPaletteOverlay* delegate_ptr = delegate.get();
  delegate_ptr->Init(browser_view);

  views::Widget::InitParams params(
      views::Widget::InitParams::Ownership::NATIVE_WIDGET_OWNS_WIDGET,
      views::Widget::InitParams::Type::TYPE_WINDOW_FRAMELESS);
  params.parent = browser_view->GetWidget()->GetNativeView();
  params.delegate = delegate.release();
  params.bounds = gfx::Rect(kPaletteWidth, kPaletteHeight);
  params.activatable = views::Widget::InitParams::Activatable::kYes;
  params.opacity = views::Widget::InitParams::WindowOpacity::kTranslucent;

  views::Widget* widget = new views::Widget();
  widget->Init(std::move(params));
  gfx::Rect bounds = browser_view->GetBoundsInScreen();
  const int x = bounds.x() + std::max(0, (bounds.width() - kPaletteWidth) / 2);
  const int y = bounds.y() + kPaletteTopOffset;
  widget->SetBounds(gfx::Rect(x, y, kPaletteWidth, kPaletteHeight));
  widget->AddObserver(delegate_ptr);
  auto weak = delegate_ptr->weak_ptr_factory_.GetWeakPtr();
  browser_view->veloq_palette_widget_ = widget->GetWeakPtr();
  widget->Show();
  if (weak && !widget->IsClosed()) {
    widget->Activate();
    if (weak && !widget->IsClosed()) {
      weak->web_view_->RequestFocus();
    }
  }
}

VeloqPaletteOverlay::VeloqPaletteOverlay(views::WidgetDelegateView::WdvPassKey)
    : views::WidgetDelegateView(views::WidgetDelegateView::CreatePassKey()) {}

void VeloqPaletteOverlay::Init(BrowserView* browser_view) {
  browser_view_ = browser_view->GetAsWeakPtr();
  AddAccelerator(ui::Accelerator(ui::VKEY_K, ui::EF_CONTROL_DOWN));

  SetBackground(views::CreateSolidBackground(kSurfaceColor));
  SetBorder(views::CreateRoundedRectBorder(1, 12.0f, kBorderColor));
  SetLayoutManager(std::make_unique<views::FillLayout>());

  web_view_ = AddChildView(
      std::make_unique<views::WebView>(browser_view_->GetProfile()));
  webui::SetBrowserWindowInterface(web_view_->GetWebContents(GURL("chrome://veloq-palette/")), browser_view->browser());
  web_view_->LoadInitialURL(GURL("chrome://veloq-palette"));
}

VeloqPaletteOverlay::~VeloqPaletteOverlay() = default;

bool VeloqPaletteOverlay::AcceleratorPressed(const ui::Accelerator& accelerator) {
  if (accelerator.key_code() == ui::VKEY_K) {
    if (!accelerator.IsRepeat() && GetWidget() && !GetWidget()->IsClosed()) {
      GetWidget()->Close();
    }
    return true;
  }
  return views::WidgetDelegateView::AcceleratorPressed(accelerator);
}

bool VeloqPaletteOverlay::OnKeyPressed(const ui::KeyEvent& event) {
  if (event.key_code() == ui::VKEY_ESCAPE) {
    if (GetWidget() && !GetWidget()->IsClosed()) {
      GetWidget()->Close();
    }
    return true;
  }
  return views::WidgetDelegateView::OnKeyPressed(event);
}

void VeloqPaletteOverlay::OnWidgetActivationChanged(views::Widget* widget,
                                                    bool active) {
  if (!active && widget == GetWidget() && !widget->IsClosed()) {
    widget->Close();
  }
}

void VeloqPaletteOverlay::OnWidgetDestroying(views::Widget* widget) {
  widget->RemoveObserver(this);
}

}  // namespace veloq
