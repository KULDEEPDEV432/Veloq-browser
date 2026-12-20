// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_VELOQ_VELOQ_PALETTE_OVERLAY_H_
#define CHROME_BROWSER_UI_VIEWS_VELOQ_VELOQ_PALETTE_OVERLAY_H_

#include "base/memory/raw_ptr.h"

#include "base/memory/weak_ptr.h"
#include "ui/views/widget/widget_delegate.h"
#include "ui/views/widget/widget_observer.h"

class BrowserView;

namespace views {
class WebView;
class Widget;
}  // namespace views

namespace veloq {

class VeloqPaletteOverlay : public views::WidgetDelegateView,
                            public views::WidgetObserver {
 public:
  static void Show(BrowserView* browser_view);
  static void CloseIfOpen(BrowserView* browser_view);

  explicit VeloqPaletteOverlay(views::WidgetDelegateView::WdvPassKey);
  VeloqPaletteOverlay(const VeloqPaletteOverlay&) = delete;
  VeloqPaletteOverlay& operator=(const VeloqPaletteOverlay&) = delete;
  ~VeloqPaletteOverlay() override;

  void Init(BrowserView* browser_view);

  // views::WidgetDelegateView:
  bool AcceleratorPressed(const ui::Accelerator& accelerator) override;
  bool OnKeyPressed(const ui::KeyEvent& event) override;

  // views::WidgetObserver:
  void OnWidgetActivationChanged(views::Widget* widget, bool active) override;
  void OnWidgetDestroying(views::Widget* widget) override;

 private:
  base::WeakPtr<BrowserView> browser_view_;
  raw_ptr<views::WebView> web_view_ = nullptr;
  base::WeakPtrFactory<VeloqPaletteOverlay> weak_ptr_factory_{this};
};

}  // namespace veloq

#endif  // CHROME_BROWSER_UI_VIEWS_VELOQ_VELOQ_PALETTE_OVERLAY_H_
