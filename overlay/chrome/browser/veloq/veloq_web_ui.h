#ifndef CHROME_BROWSER_VELOQ_VELOQ_WEB_UI_H_
#define CHROME_BROWSER_VELOQ_VELOQ_WEB_UI_H_

#include "chrome/common/webui_url_constants.h"
#include "content/public/browser/web_ui_controller.h"
#include "content/public/browser/webui_config.h"
#include "content/public/common/url_constants.h"

namespace veloq {

class VeloqNewTabUI : public content::WebUIController {
 public:
  explicit VeloqNewTabUI(content::WebUI* web_ui);
  ~VeloqNewTabUI() override;
};

class VeloqNewTabUIConfig : public content::DefaultWebUIConfig<VeloqNewTabUI> {
 public:
  VeloqNewTabUIConfig()
      : DefaultWebUIConfig(content::kChromeUIScheme,
                           chrome::kChromeUINewTabPageHost) {}
};

class VeloqShieldUI : public content::WebUIController {
 public:
  explicit VeloqShieldUI(content::WebUI* web_ui);
  ~VeloqShieldUI() override;
};

class VeloqShieldUIConfig : public content::DefaultWebUIConfig<VeloqShieldUI> {
 public:
  VeloqShieldUIConfig()
      : DefaultWebUIConfig(content::kChromeUIScheme, "veloq-shield") {}
};

class VeloqWelcomeUI : public content::WebUIController {
 public:
  explicit VeloqWelcomeUI(content::WebUI* web_ui);
  ~VeloqWelcomeUI() override;
};

class VeloqWelcomeUIConfig
    : public content::DefaultWebUIConfig<VeloqWelcomeUI> {
 public:
  VeloqWelcomeUIConfig()
      : DefaultWebUIConfig(content::kChromeUIScheme, "veloq-welcome") {}
};

}  // namespace veloq

#endif  // CHROME_BROWSER_VELOQ_VELOQ_WEB_UI_H_