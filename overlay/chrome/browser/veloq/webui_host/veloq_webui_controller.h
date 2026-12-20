// Copyright 2026 The Veloq Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_VELOQ_WEBUI_HOST_VELOQ_WEBUI_CONTROLLER_H_
#define CHROME_BROWSER_VELOQ_WEBUI_HOST_VELOQ_WEBUI_CONTROLLER_H_

#include <memory>
#include <string>

#include "chrome/browser/veloq/features/veloq_features.mojom.h"
#include "chrome/browser/veloq/features/veloq_features_handler.h"
#include "content/public/browser/webui_config.h"
#include "content/public/common/url_constants.h"
#include "mojo/public/cpp/bindings/pending_receiver.h"
#include "ui/webui/mojo_web_ui_controller.h"

namespace content {
class WebUI;
}  // namespace content

namespace veloq {

class VeloqBrowserDataProvider;

// WebUIController hosting all Veloq WebUI surfaces:
// - veloq-newtab
// - veloq-downloads
// - veloq-history
// - veloq-clipvault
// - veloq-ai
// - veloq-palette
// - veloq-search
class VeloqWebUIController : public ui::MojoWebUIController {
 public:
  VeloqWebUIController(content::WebUI* web_ui, const GURL& url);
  ~VeloqWebUIController() override;

  VeloqWebUIController(const VeloqWebUIController&) = delete;
  VeloqWebUIController& operator=(const VeloqWebUIController&) = delete;

  // Instantiates VeloqFeaturesHandler, attaches VeloqBrowserDataProvider,
  // and binds the Mojo receiver.
  void BindInterface(
      mojo::PendingReceiver<mojom::VeloqFeaturesHandler> receiver);

  static void SetupWebUIDataSource(content::WebUI* web_ui,
                                   const std::string& host);

  WEB_UI_CONTROLLER_TYPE_DECL();

 private:
  std::unique_ptr<VeloqFeaturesHandler> features_handler_;
};

class VeloqUIConfig : public content::DefaultWebUIConfig<VeloqWebUIController> {
 public:
  using DefaultWebUIConfig::DefaultWebUIConfig;
  bool IsWebUIEnabled(content::BrowserContext* context) override;
};

// Default WebUIConfigs for Veloq pages
class VeloqNewTabUIConfig : public VeloqUIConfig {
 public:
  VeloqNewTabUIConfig()
      : VeloqUIConfig(content::kChromeUIScheme, "veloq-newtab") {}
};

class VeloqDownloadsUIConfig : public VeloqUIConfig {
 public:
  VeloqDownloadsUIConfig()
      : VeloqUIConfig(content::kChromeUIScheme, "veloq-downloads") {}
};

class VeloqHistoryUIConfig : public VeloqUIConfig {
 public:
  VeloqHistoryUIConfig()
      : VeloqUIConfig(content::kChromeUIScheme, "veloq-history") {}
};

class VeloqClipVaultUIConfig : public VeloqUIConfig {
 public:
  VeloqClipVaultUIConfig()
      : VeloqUIConfig(content::kChromeUIScheme, "veloq-clipvault") {}
};

class VeloqAiUIConfig : public VeloqUIConfig {
 public:
  VeloqAiUIConfig() : VeloqUIConfig(content::kChromeUIScheme, "veloq-ai") {}
};

class VeloqPaletteUIConfig : public VeloqUIConfig {
 public:
  VeloqPaletteUIConfig()
      : VeloqUIConfig(content::kChromeUIScheme, "veloq-palette") {}
};

class VeloqSearchUIConfig : public VeloqUIConfig {
 public:
  VeloqSearchUIConfig()
      : VeloqUIConfig(content::kChromeUIScheme, "veloq-search") {}
};

}  // namespace veloq

#endif  // CHROME_BROWSER_VELOQ_WEBUI_HOST_VELOQ_WEBUI_CONTROLLER_H_
