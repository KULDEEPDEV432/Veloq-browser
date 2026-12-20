#include "chrome/browser/veloq/veloq_web_ui.h"

#include <atomic>
#include <cctype>
#include <memory>
#include <string>
#include <utility>

#include "base/base_paths.h"
#include "base/files/file_path.h"
#include "base/files/file_util.h"
#include "base/functional/bind.h"
#include "base/json/json_reader.h"
#include "base/json/json_writer.h"
#include "base/memory/ref_counted_memory.h"
#include "base/memory/weak_ptr.h"
#include "base/path_service.h"
#include "base/task/thread_pool.h"
#include "base/values.h"
#include "chrome/browser/veloq/veloq_shield_bridge.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/web_ui.h"
#include "content/public/browser/web_ui_data_source.h"
#include "content/public/browser/web_ui_message_handler.h"
#include "services/network/public/mojom/content_security_policy.mojom.h"

namespace veloq {
namespace {

std::atomic<int> g_autopilot_mode{0};

bool IsSafeCallbackName(const std::string& name) {
  if (name.empty() || name.size() > 80) {
    return false;
  }
  for (char c : name) {
    if (!std::isalnum(static_cast<unsigned char>(c)) && c != '_') {
      return false;
    }
  }
  return true;
}

scoped_refptr<base::RefCountedMemory> ReadWebUIFileOnThreadPool(
    const std::string& subdir,
    const std::string& raw_path) {
  std::string path = raw_path;
  size_t qpos = path.find_first_of("?#");
  if (qpos != std::string::npos) {
    path = path.substr(0, qpos);
  }
  if (path.empty() || path == "/") {
    path = "index.html";
  }
  if (path.find("..") != std::string::npos ||
      path.find('\\') != std::string::npos || path[0] == '/') {
    return nullptr;
  }

  base::FilePath exe_dir;
  if (!base::PathService::Get(base::DIR_MODULE, &exe_dir)) {
    return nullptr;
  }
  base::FilePath webui_root = exe_dir.AppendASCII("veloq_webui");

  // First try inside the page's own folder (e.g. new_tab/new_tab.js)
  base::FilePath candidate =
      webui_root.AppendASCII(subdir).AppendASCII(path);
  if (!base::PathExists(candidate)) {
    // Fallback to shared assets (e.g. theme/tokens.css, branding/logo.svg)
    candidate = webui_root.AppendASCII(path);
  }

  std::string content;
  if (!base::ReadFileToString(candidate, &content)) {
    return nullptr;
  }
  return base::MakeRefCounted<base::RefCountedString>(std::move(content));
}

void HandleVeloqWebUIRequest(
    const std::string& subdir,
    const std::string& path,
    content::WebUIDataSource::GotDataCallback callback) {
  base::ThreadPool::PostTaskAndReplyWithResult(
      FROM_HERE, {base::MayBlock(), base::TaskPriority::USER_BLOCKING},
      base::BindOnce(&ReadWebUIFileOnThreadPool, subdir, path),
      std::move(callback));
}

base::FilePath GetSpeedDialsPath() {
  base::FilePath exe_dir;
  base::PathService::Get(base::DIR_MODULE, &exe_dir);
  return exe_dir.AppendASCII("veloq_speed_dials.json");
}

base::ListValue CreateInitialSpeedDials() {
  base::ListValue list;
  auto add = [&list](const char* url, const char* title, const char* icon) {
    base::DictValue item;
    item.Set("url", url);
    item.Set("title", title);
    item.Set("icon", icon);
    list.Append(std::move(item));
  };
  add("https://www.google.com", "Google", "G");
  add("https://www.youtube.com", "YouTube", "YT");
  add("https://github.com", "GitHub", "GH");
  add("https://mail.google.com", "Gmail", "M");
  add("https://www.reddit.com", "Reddit", "R");
  add("chrome://veloq-shield/", "Veloq Shield", "VS");
  return list;
}

base::ListValue LoadSpeedDialsOnThreadPool() {
  base::FilePath path = GetSpeedDialsPath();
  std::string json_str;
  if (base::ReadFileToString(path, &json_str)) {
    auto parsed =
        base::JSONReader::Read(json_str, base::JSON_PARSE_CHROMIUM_EXTENSIONS);
    if (parsed.has_value() && parsed->is_list()) {
      return std::move(*parsed).TakeList();
    }
  }
  base::ListValue initial = CreateInitialSpeedDials();
  if (auto serialized = base::WriteJson(initial); serialized.has_value()) {
    base::WriteFile(path, *serialized);
  }
  return initial;
}

void AddSpeedDialOnThreadPool(const std::string& url,
                              const std::string& title) {
  base::ListValue list = LoadSpeedDialsOnThreadPool();
  base::DictValue item;
  item.Set("url", url);
  item.Set("title", title);
  item.Set("icon", title.empty() ? "W" : title.substr(0, 1));
  list.Append(std::move(item));
  if (auto serialized = base::WriteJson(list); serialized.has_value()) {
    base::WriteFile(GetSpeedDialsPath(), *serialized);
  }
}

void RemoveSpeedDialOnThreadPool(int index) {
  base::ListValue list = LoadSpeedDialsOnThreadPool();
  if (index >= 0 && static_cast<size_t>(index) < list.size()) {
    list.erase(list.begin() + index);
    if (auto serialized = base::WriteJson(list); serialized.has_value()) {
      base::WriteFile(GetSpeedDialsPath(), *serialized);
    }
  }
}

class VeloqWebUIMessageHandler : public content::WebUIMessageHandler {
 public:
  VeloqWebUIMessageHandler() = default;
  ~VeloqWebUIMessageHandler() override = default;

  void RegisterMessages() override {
    web_ui()->RegisterMessageCallback(
        "getShieldStats",
        base::BindRepeating(&VeloqWebUIMessageHandler::HandleGetShieldStats,
                            base::Unretained(this)));
    web_ui()->RegisterMessageCallback(
        "setShieldLevel",
        base::BindRepeating(&VeloqWebUIMessageHandler::HandleSetShieldLevel,
                            base::Unretained(this)));
    web_ui()->RegisterMessageCallback(
        "whitelistDomain",
        base::BindRepeating(&VeloqWebUIMessageHandler::HandleWhitelistDomain,
                            base::Unretained(this)));
    web_ui()->RegisterMessageCallback(
        "updateFilterLists",
        base::BindRepeating(&VeloqWebUIMessageHandler::HandleUpdateFilterLists,
                            base::Unretained(this)));
    web_ui()->RegisterMessageCallback(
        "getAutoPilotMode",
        base::BindRepeating(&VeloqWebUIMessageHandler::HandleGetAutoPilotMode,
                            base::Unretained(this)));
    web_ui()->RegisterMessageCallback(
        "setAutoPilotMode",
        base::BindRepeating(&VeloqWebUIMessageHandler::HandleSetAutoPilotMode,
                            base::Unretained(this)));
    web_ui()->RegisterMessageCallback(
        "getSpeedDials",
        base::BindRepeating(&VeloqWebUIMessageHandler::HandleGetSpeedDials,
                            base::Unretained(this)));
    web_ui()->RegisterMessageCallback(
        "setSpeedDial",
        base::BindRepeating(&VeloqWebUIMessageHandler::HandleSetSpeedDial,
                            base::Unretained(this)));
    web_ui()->RegisterMessageCallback(
        "removeSpeedDial",
        base::BindRepeating(&VeloqWebUIMessageHandler::HandleRemoveSpeedDial,
                            base::Unretained(this)));
  }

 private:
  void ReplyToCallback(const std::string& cb_id, base::Value result) {
    if (!IsSafeCallbackName(cb_id) || !IsJavascriptAllowed()) {
      return;
    }
    CallJavascriptFunction(cb_id, result);
  }

  void HandleGetShieldStats(const base::ListValue& args) {
    AllowJavascript();
    if (args.empty() || !args[0].is_string()) {
      return;
    }
    const std::string cb_id = args[0].GetString();
    ShieldStatsSnapshot s = GetLiveShieldStats();

    base::DictValue dict;
    dict.Set("ads_blocked", static_cast<double>(s.ads_blocked));
    dict.Set("trackers_blocked", static_cast<double>(s.trackers_blocked));
    dict.Set("bytes_saved", static_cast<double>(s.bytes_saved));
    dict.Set("ms_saved", static_cast<double>(s.ms_saved));
    dict.Set("fp_normalized", static_cast<double>(s.fp_normalized));
    dict.Set("clipboard_blocked", static_cast<double>(s.clipboard_blocked));
    dict.Set("safepay_passed", static_cast<double>(s.safepay_passed));
    ReplyToCallback(cb_id, base::Value(std::move(dict)));
  }

  void HandleSetShieldLevel(const base::ListValue& args) {
    AllowJavascript();
    if (args.empty() || !args[0].is_int()) {
      return;
    }
    SetShieldLevel(args[0].GetInt());
  }

  void HandleWhitelistDomain(const base::ListValue& args) {
    AllowJavascript();
    if (args.empty() || !args[0].is_string()) {
      return;
    }
    WhitelistDomain(args[0].GetString());
  }

  void HandleUpdateFilterLists(const base::ListValue& args) {
    AllowJavascript();
    if (args.empty() || !args[0].is_string()) {
      return;
    }
    std::string cb_id = args[0].GetString();
    base::ThreadPool::PostTaskAndReplyWithResult(
        FROM_HERE, {base::MayBlock(), base::TaskPriority::USER_VISIBLE},
        base::BindOnce(&ReloadFilterLists),
        base::BindOnce(&VeloqWebUIMessageHandler::OnFiltersReloaded,
                       weak_factory_.GetWeakPtr(), std::move(cb_id)));
  }

  void OnFiltersReloaded(std::string cb_id, bool ok) {
    ReplyToCallback(cb_id, base::Value(ok));
  }

  void HandleGetAutoPilotMode(const base::ListValue& args) {
    AllowJavascript();
    if (args.empty() || !args[0].is_string()) {
      return;
    }
    ReplyToCallback(args[0].GetString(),
                    base::Value(g_autopilot_mode.load()));
  }

  void HandleSetAutoPilotMode(const base::ListValue& args) {
    AllowJavascript();
    if (args.empty() || !args[0].is_int()) {
      return;
    }
    int mode = args[0].GetInt();
    g_autopilot_mode.store(mode);
    // Sync AutoPilot privacy/eco mode with Brave Shield protection level
    if (mode == 2) {
      SetShieldLevel(0);  // Aggressive
    } else {
      SetShieldLevel(1);  // Standard
    }
  }

  void HandleGetSpeedDials(const base::ListValue& args) {
    AllowJavascript();
    if (args.empty() || !args[0].is_string()) {
      return;
    }
    std::string cb_id = args[0].GetString();
    base::ThreadPool::PostTaskAndReplyWithResult(
        FROM_HERE, {base::MayBlock(), base::TaskPriority::USER_VISIBLE},
        base::BindOnce(&LoadSpeedDialsOnThreadPool),
        base::BindOnce(&VeloqWebUIMessageHandler::OnSpeedDialsLoaded,
                       weak_factory_.GetWeakPtr(), std::move(cb_id)));
  }

  void OnSpeedDialsLoaded(std::string cb_id, base::ListValue list) {
    ReplyToCallback(cb_id, base::Value(std::move(list)));
  }

  void HandleSetSpeedDial(const base::ListValue& args) {
    AllowJavascript();
    if (args.size() < 2 || !args[0].is_string() || !args[1].is_string()) {
      return;
    }
    base::ThreadPool::PostTask(
        FROM_HERE, {base::MayBlock(), base::TaskPriority::BEST_EFFORT},
        base::BindOnce(&AddSpeedDialOnThreadPool, args[0].GetString(),
                       args[1].GetString()));
  }

  void HandleRemoveSpeedDial(const base::ListValue& args) {
    AllowJavascript();
    if (args.empty() || !args[0].is_int()) {
      return;
    }
    base::ThreadPool::PostTask(
        FROM_HERE, {base::MayBlock(), base::TaskPriority::BEST_EFFORT},
        base::BindOnce(&RemoveSpeedDialOnThreadPool, args[0].GetInt()));
  }

  base::WeakPtrFactory<VeloqWebUIMessageHandler> weak_factory_{this};
};

void SetupVeloqDataSource(content::WebUI* web_ui,
                          const char* host,
                          const char* subdir) {
  content::WebUIDataSource* source = content::WebUIDataSource::CreateAndAdd(
      web_ui->GetWebContents()->GetBrowserContext(), host);
  source->DisableTrustedTypesCSP();
  source->OverrideContentSecurityPolicy(
      network::mojom::CSPDirectiveName::StyleSrc,
      "style-src 'self' 'unsafe-inline';");
  source->OverrideContentSecurityPolicy(
      network::mojom::CSPDirectiveName::ScriptSrc,
      "script-src 'self' 'unsafe-inline';");
  source->OverrideContentSecurityPolicy(
      network::mojom::CSPDirectiveName::ImgSrc,
      "img-src 'self' data: https: http: chrome:;");
  source->SetRequestFilter(
      base::BindRepeating([](const std::string&) { return true; }),
      base::BindRepeating(&HandleVeloqWebUIRequest, std::string(subdir)));
  web_ui->AddMessageHandler(std::make_unique<VeloqWebUIMessageHandler>());
}

}  // namespace

VeloqNewTabUI::VeloqNewTabUI(content::WebUI* web_ui)
    : content::WebUIController(web_ui) {
  SetupVeloqDataSource(web_ui, chrome::kChromeUINewTabPageHost, "new_tab");
}
VeloqNewTabUI::~VeloqNewTabUI() = default;

VeloqShieldUI::VeloqShieldUI(content::WebUI* web_ui)
    : content::WebUIController(web_ui) {
  SetupVeloqDataSource(web_ui, "veloq-shield", "shield_popup");
}
VeloqShieldUI::~VeloqShieldUI() = default;

VeloqWelcomeUI::VeloqWelcomeUI(content::WebUI* web_ui)
    : content::WebUIController(web_ui) {
  SetupVeloqDataSource(web_ui, "veloq-welcome", "welcome_setup");
}
VeloqWelcomeUI::~VeloqWelcomeUI() = default;

}  // namespace veloq