// Copyright 2026 The Veloq Authors
#include "base/files/file_util.h"
#include "base/files/important_file_writer.h"
#include "base/json/json_reader.h"
#include "base/json/json_writer.h"
#include "base/no_destructor.h"
#include "base/task/sequenced_task_runner.h"
#include "base/task/thread_pool.h"
#include "base/uuid.h"
#include "chrome/browser/veloq/features/veloq_features_handler.h"
#include "chrome/browser/profiles/profile.h"
#include "content/public/browser/web_contents.h"
#include "chrome/browser/themes/theme_service.h"
#include "chrome/browser/themes/theme_service_factory.h"
#include "third_party/skia/include/core/SkColor.h"
#include "base/base64.h"
#include <array>
#include "build/build_config.h"
#if BUILDFLAG(IS_WIN)
#include <windows.h>
#undef GetClassName
#undef GetObject
#endif
#include "url/gurl.h"

namespace veloq {
namespace {

base::SequencedTaskRunner& StateRunner() {
  static base::NoDestructor<scoped_refptr<base::SequencedTaskRunner>> runner(
      base::ThreadPool::CreateSequencedTaskRunner(
          {base::MayBlock(), base::TaskPriority::BEST_EFFORT,
           base::TaskShutdownBehavior::BLOCK_SHUTDOWN}));
  return **runner;
}

// All pages serialize read-modify-replace transactions on the same sequence.
base::DictValue InitialState() {
  base::ListValue shortcuts;
  for (const auto& [title, url] :
       std::initializer_list<std::pair<const char*, const char*>>{
           {"Gemini", "https://gemini.google.com/"},
           {"YouTube", "https://www.youtube.com/"},
           {"GitHub", "https://github.com/"},
           {"Instagram", "https://www.instagram.com/"},
           {"Wikipedia", "https://www.wikipedia.org/"},
           {"ChatGPT", "https://chatgpt.com/"},
           {"Reddit", "https://www.reddit.com/"}}) {
    shortcuts.Append(
        base::DictValue().Set("id", title).Set("title", title).Set("url", url));
  }
  return base::DictValue().Set("shortcuts", std::move(shortcuts));
}

std::optional<base::DictValue> Load(const base::FilePath& dir) {
  const auto state_path = dir.AppendASCII("veloq_state.json");
  auto initialize =
      [&](base::DictValue state) -> std::optional<base::DictValue> {
    auto json = base::WriteJson(state);
    if (!json ||
        !base::ImportantFileWriter::WriteFileAtomically(state_path, *json)) {
      return std::nullopt;
    }
    return state;
  };
  auto path = state_path;
  bool migrate = !base::PathExists(path);
  if (migrate) {
    path = dir.AppendASCII("VeloqClipVault.json");
    if (!base::PathExists(path)) {
      return initialize(InitialState());
    }
  }
  std::string json;
  if (!base::ReadFileToString(path, &json)) {
    return std::nullopt;
  }
  auto root =
      base::JSONReader::ReadDict(json, base::JSON_PARSE_CHROMIUM_EXTENSIONS);
  if (root && migrate) {
    auto state = InitialState();
    for (auto key : {"scratchpad", "snippets"}) {
      if (auto old = root->Extract(key)) {
        state.Set(key, std::move(*old));
      }
    }
    return initialize(std::move(state));
  }
  if (root) {
    if (auto* prefs = root->FindDict("prefs"); prefs && prefs->contains("ai_provider")) {
      const auto* legacy = prefs->FindString("ai_provider");
      if (legacy && (*legacy == "gemini" || *legacy == "ollama" || *legacy == "openai")) {
        const std::string provider = *legacy;
        if (!prefs->contains("aiProvider")) {
          prefs->Set("aiProvider", provider);
        }
        for (const auto& [old_key, suffix] : {
                 std::pair{"ai_api_key", "ApiKey"}, {"ai_base_url", "BaseUrl"},
                 {"ai_model", "Model"}}) {
          auto value = prefs->Extract(old_key);
          if (value && value->is_string() && !prefs->contains(provider + suffix)) {
            prefs->Set(provider + suffix, std::move(*value));
          }
        }
        prefs->Remove("ai_provider");
        if (!root->contains("shortcuts")) {
          root->Set("shortcuts", std::move(*InitialState().Extract("shortcuts")));
        }
        return initialize(std::move(*root));
      }
    }
  }
  if (root && !root->contains("shortcuts")) {
    root->Set("shortcuts", std::move(*InitialState().Extract("shortcuts")));
    return initialize(std::move(*root));
  }
  return root;
}

// Accessed only on StateRunner. Failed reads are retried on the next request.
const base::DictValue* CachedState(StateCache& cache, const base::FilePath& dir) {
  if (!cache.data) {
    cache.data = Load(dir);
  }
  return cache.data ? &*cache.data : nullptr;
}

std::string Field(const base::DictValue& dict, std::string_view key) {
  const auto* value = dict.FindString(key);
  return value ? *value : std::string();
}

base::flat_map<std::string, std::string> Strings(const base::DictValue& root,
                                                 const char* key) {
  base::flat_map<std::string, std::string> result;
  if (const auto* dict = root.FindDict(key)) {
    for (const auto [k, v] : *dict) {
      if (v.is_string()) {
        result[k] = v.GetString();
      }
    }
  }
  return result;
}

bool RemoveItem(const char* key, std::string id, base::DictValue& root) {
  auto* items = root.FindList(key);
  return items && items->EraseIf([&](const base::Value& item) {
    return item.is_dict() && Field(item.GetDict(), "id") == id;
  }) != 0;
}

std::vector<mojom::WorkspacePtr> Workspaces(base::DictValue root) {
  std::vector<mojom::WorkspacePtr> result;
  if (auto* list = root.FindList("workspaces")) {
    for (const auto& value : *list) {
      auto* d = value.GetIfDict();
      if (!d || !d->FindList("urls")) {
        continue;
      }
      auto item = mojom::Workspace::New();
      item->id = Field(*d, "id");
      item->name = Field(*d, "name");
      item->color = Field(*d, "color");
      for (const auto& url : *d->FindList("urls")) {
        if (url.is_string()) {
          item->urls.push_back(url.GetString());
        }
      }
      result.push_back(std::move(item));
    }
  }
  return result;
}

}  // namespace

void VeloqFeaturesHandler::ReadState(
    base::OnceCallback<void(base::DictValue)> callback) {
  StateRunner().PostTaskAndReplyWithResult(
      FROM_HERE,
      base::BindOnce(
          [](scoped_refptr<StateCache> cache, base::FilePath path) {
            const auto* state = CachedState(*cache, path);
            return state ? state->Clone() : base::DictValue();
          },
          state_cache_, profile_path_),
      std::move(callback));
}

void VeloqFeaturesHandler::UpdateState(
    base::OnceCallback<bool(base::DictValue&)> change,
    base::OnceCallback<void(bool)> callback) {
  StateRunner().PostTaskAndReplyWithResult(
      FROM_HERE,
      base::BindOnce(
          [](scoped_refptr<StateCache> cache, base::FilePath dir,
             base::OnceCallback<bool(base::DictValue&)> change) {
            const auto* state = CachedState(*cache, dir);
            if (!state) {
              return false;
            }
            auto updated = state->Clone();
            if (!std::move(change).Run(updated)) {
              return false;
            }
            auto json = base::WriteJson(updated);
            if (!json || !base::ImportantFileWriter::WriteFileAtomically(
                             dir.AppendASCII("veloq_state.json"), *json)) {
              return false;
            }
            cache->data = std::move(updated);
            return true;
          },
          state_cache_, profile_path_, std::move(change)),
      std::move(callback));
}

void VeloqFeaturesHandler::GetScratchpad(GetScratchpadCallback callback) {
  ReadState(base::BindOnce([](base::DictValue root) {
              return Field(root, "scratchpad");
            }).Then(std::move(callback)));
}

void VeloqFeaturesHandler::SetScratchpad(const std::string& content,
                                         SetScratchpadCallback callback) {
  SaveScratchpad(content, std::move(callback));
}

void VeloqFeaturesHandler::SaveScratchpad(const std::string& content,
                                          SaveScratchpadCallback callback) {
  UpdateState(base::BindOnce(
                  [](std::string text, base::DictValue& root) {
                    root.Set("scratchpad", std::move(text));
                    return true;
                  },
                  content),
              std::move(callback));
}

void VeloqFeaturesHandler::GetSnippets(GetSnippetsCallback callback) {
  ReadState(base::BindOnce([](base::DictValue root) {
              return Strings(root, "snippets");
            }).Then(std::move(callback)));
}

void VeloqFeaturesHandler::SaveSnippet(const std::string& trigger,
                                       const std::string& replacement,
                                       SaveSnippetCallback callback) {
  UpdateState(base::BindOnce(
                  [](std::string key, std::string text, base::DictValue& root) {
                    if (key.empty()) {
                      return false;
                    }
                    root.EnsureDict("snippets")->Set(key, std::move(text));
                    return true;
                  },
                  trigger, replacement),
              std::move(callback));
}

void VeloqFeaturesHandler::DeleteSnippet(const std::string& trigger,
                                         DeleteSnippetCallback callback) {
  UpdateState(base::BindOnce(
                  [](std::string key, base::DictValue& root) {
                    return root.EnsureDict("snippets")->Remove(key);
                  },
                  trigger),
              std::move(callback));
}

void VeloqFeaturesHandler::GetVeloqPrefs(GetVeloqPrefsCallback callback) {
  ReadState(base::BindOnce([](base::DictValue root) {
              return Strings(root, "prefs");
            }).Then(std::move(callback)));
}


#if BUILDFLAG(IS_WIN)
namespace {
struct BackdropSwitchParams {
  BOOL dark_mode;
  DWORD backdrop_type;
};

BOOL CALLBACK ApplyBackdropEnumProc(HWND hwnd, LPARAM lparam) {
  if (!::IsWindowVisible(hwnd) || ::GetWindow(hwnd, GW_OWNER) != nullptr) {
    return TRUE;
  }
  const auto* p = reinterpret_cast<const BackdropSwitchParams*>(lparam);
  using DwmSetAttrFn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
  if (HMODULE dwm = ::GetModuleHandleW(L"dwmapi.dll")) {
    if (auto fn = reinterpret_cast<DwmSetAttrFn>(
            ::GetProcAddress(dwm, "DwmSetWindowAttribute"))) {
      constexpr DWORD kDwmUseImmersiveDarkMode = 20;
      constexpr DWORD kDwmSystemBackdropType = 38;
      fn(hwnd, kDwmUseImmersiveDarkMode, &p->dark_mode, sizeof(p->dark_mode));
      fn(hwnd, kDwmSystemBackdropType, &p->backdrop_type,
         sizeof(p->backdrop_type));
    }
  }
  return TRUE;
}

void ApplyVeloqWindowBackdropLive(bool dark, bool acrylic) {
  // Always use hardware-accelerated Mica Alt (4) without DwmExtendFrameIntoClientArea(-1)
  // to prevent DWM compositor stalls, modal ghosting, and under-tab UI bleed-through.
  BackdropSwitchParams params{dark ? TRUE : FALSE, acrylic ? 3u : 4u};
  ::EnumThreadWindows(::GetCurrentThreadId(), &ApplyBackdropEnumProc,
                      reinterpret_cast<LPARAM>(&params));
}
}  // namespace
#endif

namespace {

bool ParseHexRgbColor(const std::string& hex, SkColor* out) {
  if (hex.size() != 7 || hex[0] != '#') return false;
  auto hexVal = [](char c) -> int {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
  };
  int r1 = hexVal(hex[1]), r2 = hexVal(hex[2]);
  int g1 = hexVal(hex[3]), g2 = hexVal(hex[4]);
  int b1 = hexVal(hex[5]), b2 = hexVal(hex[6]);
  if (r1 < 0 || r2 < 0 || g1 < 0 || g2 < 0 || b1 < 0 || b2 < 0) return false;
  uint8_t r = static_cast<uint8_t>((r1 << 4) | r2);
  uint8_t g = static_cast<uint8_t>((g1 << 4) | g2);
  uint8_t b = static_cast<uint8_t>((b1 << 4) | b2);
  // Reserve exact Velvet (#7C3AED) & Crystal (#0EA5E9) sentinel tokens
  SkColor c = SkColorSetRGB(r, g, b);
  if (c == SkColorSetRGB(0x7C, 0x3A, 0xED) ||
      c == SkColorSetRGB(0x0E, 0xA5, 0xE9)) {
    c = SkColorSetRGB(r, g, b == 0xFF ? 0xFE : static_cast<uint8_t>(b + 1));
  }
  *out = c;
  return true;
}

std::string ReadDesktopWallpaperBytesForSync() {
#if BUILDFLAG(IS_WIN)
  std::string bytes;
  std::array<wchar_t, MAX_PATH> appdata_buf{};
  const DWORD len = ::GetEnvironmentVariableW(
      L"APPDATA", appdata_buf.data(), static_cast<DWORD>(appdata_buf.size()));
  if (len > 0 && len < appdata_buf.size()) {
    const base::FilePath transcoded =
        base::FilePath(std::wstring(appdata_buf.data(), len))
            .Append(L"Microsoft")
            .Append(L"Windows")
            .Append(L"Themes")
            .Append(L"TranscodedWallpaper");
    if (base::ReadFileToString(transcoded, &bytes) && !bytes.empty()) {
      return bytes;
    }
  }
  std::array<wchar_t, MAX_PATH> wp_buf{};
  if (::SystemParametersInfoW(SPI_GETDESKWALLPAPER,
                              static_cast<UINT>(wp_buf.size()), wp_buf.data(),
                              0) &&
      wp_buf[0] != L'\0') {
    if (base::ReadFileToString(base::FilePath(wp_buf.data()), &bytes) &&
        !bytes.empty()) {
      return bytes;
    }
  }
#endif
  return {};
}

void PersistVeloqAppearanceOnBg(base::FilePath profile_path,
                                std::string theme,
                                std::string wallpaper_mode,
                                std::string wallpaper_accent,
                                bool wallpaper_is_dark,
                                std::string wallpaper_thumb_b64,
                                std::string wallpaper_sync_url) {
  const base::FilePath meta_path =
      profile_path.Append(FILE_PATH_LITERAL("VeloqThemeSync.json"));
  const base::FilePath bg_jpg_path =
      profile_path.Append(FILE_PATH_LITERAL("VeloqActiveWallpaper.jpg"));
  const base::FilePath media_sync_path =
      profile_path.Append(FILE_PATH_LITERAL("VeloqWallpaperSync.txt"));

  base::DictValue meta;
  meta.Set("theme", theme);
  meta.Set("wallpaper_mode", wallpaper_mode);
  meta.Set("wallpaper_accent", wallpaper_accent);
  meta.Set("wallpaper_is_dark", wallpaper_is_dark);
  if (auto json = base::WriteJson(meta)) {
    base::WriteFile(meta_path, *json);
  }

  if (wallpaper_mode == "photo" || wallpaper_mode == "animated") {
    if (!wallpaper_thumb_b64.empty()) {
      std::string decoded;
      if (base::Base64Decode(wallpaper_thumb_b64, &decoded) &&
          !decoded.empty()) {
        base::WriteFile(bg_jpg_path, decoded);
      }
    }
    if (!wallpaper_sync_url.empty()) {
      base::WriteFile(media_sync_path, wallpaper_sync_url);
    }
  } else if (theme == "crystal") {
    if (!wallpaper_thumb_b64.empty()) {
      std::string decoded;
      if (base::Base64Decode(wallpaper_thumb_b64, &decoded) &&
          !decoded.empty()) {
        base::WriteFile(bg_jpg_path, decoded);
      }
      if (!wallpaper_sync_url.empty()) {
        base::WriteFile(media_sync_path, wallpaper_sync_url);
      }
    } else {
      std::string wp_bytes = ReadDesktopWallpaperBytesForSync();
      if (!wp_bytes.empty() && wp_bytes.size() <= 1200 * 1024) {
        base::WriteFile(bg_jpg_path, wp_bytes);
        std::string data_url = "data:image/jpeg;base64," +
                               base::Base64Encode(base::as_byte_span(wp_bytes));
        base::WriteFile(media_sync_path, data_url);
      }
    }
  } else {
    base::DeleteFile(bg_jpg_path);
    base::DeleteFile(media_sync_path);
  }
}

}  // namespace
void VeloqFeaturesHandler::SetVeloqPrefs(
    const base::flat_map<std::string, std::string>& prefs,
    SetVeloqPrefsCallback callback) {  if (web_contents_) {
    const auto theme_it = prefs.find("theme");
    const auto mode_it = prefs.find("wallpaper_mode");
    const auto accent_it = prefs.find("wallpaper_accent");
    const auto dark_it = prefs.find("wallpaper_is_dark");
    const auto thumb_it = prefs.find("wallpaper_thumb_b64");
    const auto sync_url_it = prefs.find("wallpaper_sync_url");

    const bool has_appearance_change =
        theme_it != prefs.end() || mode_it != prefs.end() ||
        accent_it != prefs.end() || dark_it != prefs.end() ||
        thumb_it != prefs.end();

    if (has_appearance_change) {
      static base::NoDestructor<std::string> g_cur_theme_box("frost");
      static base::NoDestructor<std::string> g_cur_mode_box("theme");
      static base::NoDestructor<std::string> g_cur_accent_box;
      std::string& g_cur_theme = *g_cur_theme_box;
      std::string& g_cur_mode = *g_cur_mode_box;
      std::string& g_cur_accent = *g_cur_accent_box;
      static bool g_cur_is_dark = false;

      if (theme_it != prefs.end()) g_cur_theme = theme_it->second;
      if (mode_it != prefs.end()) g_cur_mode = mode_it->second;
      if (accent_it != prefs.end()) g_cur_accent = accent_it->second;
      if (dark_it != prefs.end()) {
        g_cur_is_dark = (dark_it->second == "1" || dark_it->second == "true");
      }

      if (auto* profile =
              Profile::FromBrowserContext(web_contents_->GetBrowserContext())) {
        if (auto* theme_service = ThemeServiceFactory::GetForProfile(profile)) {
          SkColor custom_color = SK_ColorTRANSPARENT;
          if ((g_cur_mode == "photo" || g_cur_mode == "animated") &&
              ParseHexRgbColor(g_cur_accent, &custom_color)) {
            theme_service->SetBrowserColorScheme(
                g_cur_is_dark ? ThemeService::BrowserColorScheme::kDark
                              : ThemeService::BrowserColorScheme::kLight);
            theme_service->SetUserColor(custom_color);
#if BUILDFLAG(IS_WIN)
            ApplyVeloqWindowBackdropLive(/*dark=*/g_cur_is_dark, /*acrylic=*/false);
#endif
          } else if (g_cur_theme == "obsidian" || g_cur_theme == "onyx") {
            g_cur_is_dark = true;
            g_cur_accent.clear();
            theme_service->SetUserColor(std::nullopt);
            theme_service->SetBrowserColorScheme(
                ThemeService::BrowserColorScheme::kDark);
#if BUILDFLAG(IS_WIN)
            ApplyVeloqWindowBackdropLive(/*dark=*/true, /*acrylic=*/false);
#endif
          } else if (g_cur_theme == "crystal") {
            const bool crystal_dark = g_cur_is_dark;
            g_cur_is_dark = crystal_dark;
            theme_service->SetBrowserColorScheme(
                crystal_dark ? ThemeService::BrowserColorScheme::kDark
                             : ThemeService::BrowserColorScheme::kLight);
            theme_service->SetUserColor(SkColorSetRGB(0x0E, 0xA5, 0xE9));
#if BUILDFLAG(IS_WIN)
            ApplyVeloqWindowBackdropLive(/*dark=*/crystal_dark, /*acrylic=*/true);
#endif
          } else if (g_cur_theme == "velvet" || g_cur_theme == "aurora") {
            g_cur_is_dark = false;
            g_cur_accent.clear();
            theme_service->SetBrowserColorScheme(
                ThemeService::BrowserColorScheme::kLight);
            theme_service->SetUserColor(SkColorSetRGB(0x7C, 0x3A, 0xED));
#if BUILDFLAG(IS_WIN)
            ApplyVeloqWindowBackdropLive(/*dark=*/false, /*acrylic=*/false);
#endif
          } else {
            g_cur_is_dark = false;
            g_cur_accent.clear();
            theme_service->SetUserColor(std::nullopt);
            theme_service->SetBrowserColorScheme(
                ThemeService::BrowserColorScheme::kLight);
#if BUILDFLAG(IS_WIN)
            ApplyVeloqWindowBackdropLive(/*dark=*/false, /*acrylic=*/false);
#endif
          }
        }
      }

      std::string thumb_b64 = (g_cur_theme == "crystal" && g_cur_mode == "theme") ? "" : (thumb_it != prefs.end() ? thumb_it->second : "");
      std::string sync_url = sync_url_it != prefs.end() ? sync_url_it->second : "";
      StateRunner().PostTask(FROM_HERE, base::BindOnce(&PersistVeloqAppearanceOnBg, profile_path_,
                         g_cur_theme, g_cur_mode, g_cur_accent, g_cur_is_dark,
                         std::move(thumb_b64), std::move(sync_url)));
    }
  }
  UpdateState(base::BindOnce(
                  [](base::flat_map<std::string, std::string> values,
                     base::DictValue& root) {
                    auto* prefs = root.EnsureDict("prefs");
                    for (const auto& [key, value] : values) {
                      if (key == "wallpaper_thumb_b64" ||
                          key == "wallpaper_sync_url") {
                        continue;
                      }
                      prefs->Set(key, value);
                    }
                    return true;
                  },
                  prefs),
              std::move(callback));
}

void VeloqFeaturesHandler::GetShortcuts(GetShortcutsCallback callback) {
  ReadState(base::BindOnce([](base::DictValue root) {
              std::vector<mojom::ShortcutPtr> result;
              if (auto* items = root.FindList("shortcuts")) {
                for (const auto& item : *items) {
                  if (auto* d = item.GetIfDict()) {
                    result.push_back(mojom::Shortcut::New(
                        Field(*d, "id"), Field(*d, "title"), Field(*d, "url")));
                  }
                }
              }
              return result;
            }).Then(std::move(callback)));
}

void VeloqFeaturesHandler::AddShortcut(const std::string& title,
                                       const std::string& url,
                                       AddShortcutCallback callback) {
  UpdateState(
      base::BindOnce(
          [](std::string title, GURL url, base::DictValue& root) {
            if (title.empty() || !url.is_valid() ||
                !url.SchemeIsHTTPOrHTTPS()) {
              return false;
            }
            base::DictValue item;
            item.Set("id", base::Uuid::GenerateRandomV4().AsLowercaseString());
            item.Set("title", std::move(title));
            item.Set("url", url.spec());
            root.EnsureList("shortcuts")->Append(std::move(item));
            return true;
          },
          title, GURL(url)),
      std::move(callback));
}

void VeloqFeaturesHandler::EditShortcut(const std::string& id,
                                        const std::string& title,
                                        const std::string& url,
                                        EditShortcutCallback callback) {
  UpdateState(base::BindOnce(
                  [](std::string id, std::string title, GURL url,
                     base::DictValue& state) {
                    if (title.empty() || !url.is_valid() ||
                        !url.SchemeIsHTTPOrHTTPS()) {
                      return false;
                    }
                    for (auto& row : *state.EnsureList("shortcuts")) {
                      if (row.is_dict() && Field(row.GetDict(), "id") == id) {
                        row.GetDict().Set("title", title);
                        row.GetDict().Set("url", url.spec());
                        return true;
                      }
                    }
                    return false;
                  },
                  id, title, GURL(url)),
              std::move(callback));
}

void VeloqFeaturesHandler::RemoveShortcut(const std::string& id,
                                          RemoveShortcutCallback callback) {
  UpdateState(base::BindOnce(&RemoveItem, "shortcuts", id),
              std::move(callback));
}

void VeloqFeaturesHandler::ReorderShortcuts(const std::vector<std::string>& ids,
                                            ReorderShortcutsCallback callback) {
  UpdateState(base::BindOnce(
                  [](std::vector<std::string> ids, base::DictValue& root) {
                    auto* items = root.EnsureList("shortcuts");
                    if (ids.size() != items->size()) {
                      return false;
                    }
                    base::DictValue by_id;
                    for (auto& item : *items) {
                      if (!item.is_dict()) {
                        return false;
                      }
                      auto key = Field(item.GetDict(), "id");
                      by_id.Set(key, std::move(item));
                    }
                    base::ListValue ordered;
                    for (const auto& id : ids) {
                      auto item = by_id.Extract(id);
                      if (!item) {
                        return false;
                      }
                      ordered.Append(std::move(*item));
                    }
                    root.Set("shortcuts", std::move(ordered));
                    return true;
                  },
                  ids),
              std::move(callback));
}

void VeloqFeaturesHandler::GetWorkspaces(GetWorkspacesCallback callback) {
  ReadState(base::BindOnce(&Workspaces).Then(std::move(callback)));
}

void VeloqFeaturesHandler::SaveCurrentAsWorkspace(
    const std::string& name,
    const std::string& color,
    SaveCurrentAsWorkspaceCallback callback) {
  GetOpenTabs(base::BindOnce(
      [](base::WeakPtr<VeloqFeaturesHandler> self, std::string name,
         std::string color, SaveCurrentAsWorkspaceCallback callback,
         std::vector<mojom::OpenTabPtr> tabs) {
        if (!self) {
          return;
        }
        base::ListValue urls;
        for (const auto& tab : tabs) {
          if (self->CanOpen(GURL(tab->url))) {
            urls.Append(tab->url);
          }
        }
        base::DictValue item;
        item.Set("id", base::Uuid::GenerateRandomV4().AsLowercaseString());
        item.Set("color", std::move(color));
        item.Set("name", name);
        if (name.empty() || urls.empty()) {
          std::move(callback).Run(false);
          return;
        }
        item.Set("urls", std::move(urls));
        self->UpdateState(
            base::BindOnce(
                [](base::DictValue item, base::DictValue& root) {
                  root.EnsureList("workspaces")->Append(std::move(item));
                  return true;
                },
                std::move(item)),
            std::move(callback));
      },
      GetWeakPtr(), name, color, std::move(callback)));
}

void VeloqFeaturesHandler::DeleteWorkspace(const std::string& id,
                                           DeleteWorkspaceCallback callback) {
  UpdateState(base::BindOnce(&RemoveItem, "workspaces", id),
              std::move(callback));
}

}  // namespace veloq
