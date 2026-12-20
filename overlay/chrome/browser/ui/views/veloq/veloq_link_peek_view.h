// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_VELOQ_VELOQ_LINK_PEEK_VIEW_H_
#define CHROME_BROWSER_UI_VIEWS_VELOQ_VELOQ_LINK_PEEK_VIEW_H_

#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "ui/views/widget/widget_delegate.h"
#include "url/gurl.h"

class BrowserView;

namespace views {
class LabelButton;
class WebView;
}  // namespace views

namespace veloq {

class VeloqLinkPeekView : public views::WidgetDelegateView {
 public:
  static void Show(BrowserView* browser_view, const GURL& url);

  VeloqLinkPeekView(const VeloqLinkPeekView&) = delete;
  VeloqLinkPeekView& operator=(const VeloqLinkPeekView&) = delete;
  ~VeloqLinkPeekView() override;

  // views::WidgetDelegateView:
  bool OnKeyPressed(const ui::KeyEvent& event) override;
  void WindowClosing() override;

 private:
  explicit VeloqLinkPeekView(views::WidgetDelegateView::WdvPassKey);
  void Init(BrowserView* browser_view, const GURL& url);

  void OpenInNewTab();
  void ClosePeek();

  base::WeakPtr<BrowserView> browser_view_;
  GURL url_;
  raw_ptr<views::LabelButton> url_label_ = nullptr;
  raw_ptr<views::WebView> web_view_ = nullptr;
};

}  // namespace veloq

#endif  // CHROME_BROWSER_UI_VIEWS_VELOQ_VELOQ_LINK_PEEK_VIEW_H_
