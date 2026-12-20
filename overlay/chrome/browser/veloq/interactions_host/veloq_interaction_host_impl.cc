#include "chrome/browser/veloq/interactions_host/veloq_interaction_host_impl.h"

#include <utility>

#include "base/functional/bind.h"
#include "base/functional/callback.h"
#include "base/no_destructor.h"
#include "base/strings/escape.h"
#include "base/strings/utf_string_conversions.h"
#include "base/values.h"
#include "base/files/file.h"
#include "base/files/file_util.h"
#include "base/json/json_reader.h"
#include "base/synchronization/lock.h"
#include "base/time/time.h"
#include "chrome/browser/veloq/interactions_host/veloq_interaction_config_store.h"
#include "content/public/browser/browser_context.h"
#include "content/public/browser/navigation_controller.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/web_contents.h"
#include "content/public/common/isolated_world_ids.h"
#include "content/public/common/referrer.h"
#include "mojo/public/cpp/bindings/pending_receiver.h"
#include "ui/base/clipboard/clipboard_buffer.h"
#include "ui/base/clipboard/scoped_clipboard_writer.h"
#include "ui/base/mojom/window_open_disposition.mojom-shared.h"
#include "ui/base/page_transition_types.h"
#include "url/gurl.h"

namespace veloq {

namespace {

constexpr int kVeloqIsolatedWorldId = content::ISOLATED_WORLD_ID_CONTENT_END;

GURL ParseOrigin(const std::string& origin) {
  return GURL(origin);
}

struct CachedVeloqAppearance {
  base::FilePath profile_path;
  base::Time meta_mtime;
  int64_t meta_size = -1;
  base::Time media_mtime;
  int64_t media_size = -1;
  std::string theme = "frost";
  std::string wallpaper_mode = "theme";
  std::string wallpaper_accent;
  bool wallpaper_is_dark = false;
  std::string wallpaper_data_url;
};

void LoadSyncedAppearance(const base::FilePath& profile_path,
                          std::string* out_theme,
                          std::string* out_mode,
                          std::string* out_accent,
                          bool* out_is_dark,
                          std::string* out_data_url) {
  static base::NoDestructor<base::Lock> g_lock;
  static base::NoDestructor<CachedVeloqAppearance> g_cache;
  base::AutoLock lock(*g_lock);

  const base::FilePath meta_path =
      profile_path.Append(FILE_PATH_LITERAL("VeloqThemeSync.json"));
  const base::FilePath media_path =
      profile_path.Append(FILE_PATH_LITERAL("VeloqWallpaperSync.txt"));

  const bool switched_profile = (g_cache->profile_path != profile_path);
  if (switched_profile) {
    g_cache->profile_path = profile_path;
    g_cache->meta_mtime = base::Time();
    g_cache->meta_size = -1;
    g_cache->media_mtime = base::Time();
    g_cache->media_size = -1;
    g_cache->theme = "frost";
    g_cache->wallpaper_mode = "theme";
    g_cache->wallpaper_accent.clear();
    g_cache->wallpaper_is_dark = false;
    g_cache->wallpaper_data_url.clear();
  }

  base::File::Info meta_info;
  if (base::GetFileInfo(meta_path, &meta_info)) {
    if (meta_info.last_modified != g_cache->meta_mtime ||
        meta_info.size != g_cache->meta_size) {
      std::string json;
      if (base::ReadFileToString(meta_path, &json)) {
        if (auto dict = base::JSONReader::ReadDict(json, base::JSON_PARSE_RFC)) {
          if (const auto* s = dict->FindString("theme"))
            g_cache->theme = *s;
          if (const auto* s = dict->FindString("wallpaper_mode"))
            g_cache->wallpaper_mode = *s;
          if (const auto* s = dict->FindString("wallpaper_accent"))
            g_cache->wallpaper_accent = *s;
          else
            g_cache->wallpaper_accent.clear();
          g_cache->wallpaper_is_dark =
              dict->FindBool("wallpaper_is_dark").value_or(false);
        }
      }
      g_cache->meta_mtime = meta_info.last_modified;
      g_cache->meta_size = meta_info.size;
    }
  }

  base::File::Info media_info;
  if (base::GetFileInfo(media_path, &media_info)) {
    if (media_info.last_modified != g_cache->media_mtime || media_info.size != g_cache->media_size) {
      std::string media;
      if (media_info.size <= 2 * 1024 * 1024 &&
          base::ReadFileToString(media_path, &media)) {
        g_cache->wallpaper_data_url = std::move(media);
      } else {
        g_cache->wallpaper_data_url.clear();
      }
      g_cache->media_mtime = media_info.last_modified;
      g_cache->media_size = media_info.size;
    }
  } else {
    g_cache->media_mtime = base::Time();
    g_cache->media_size = -1;
    g_cache->wallpaper_data_url.clear();
  }

  *out_theme = g_cache->theme;
  *out_mode = g_cache->wallpaper_mode;
  *out_accent = g_cache->wallpaper_accent;
  *out_is_dark = g_cache->wallpaper_is_dark;
  *out_data_url = g_cache->wallpaper_data_url;
}

}  // namespace

// static
base::NoDestructor<VeloqInteractionHostImpl::AiSelectionHandler>
    VeloqInteractionHostImpl::g_ai_selection_handler_;

// static
VeloqInteractionHostImpl::AiSelectionHandler&
VeloqInteractionHostImpl::GetAiSelectionHandler() {
  return *g_ai_selection_handler_;
}

// static
void VeloqInteractionHostImpl::Create(
    content::RenderFrameHost* render_frame_host,
    mojo::PendingReceiver<veloq::mojom::VeloqInteractionHost> receiver) {
  base::MakeSelfDeleting<VeloqInteractionHostImpl>(
      render_frame_host, std::move(receiver));
}

VeloqInteractionHostImpl::VeloqInteractionHostImpl(
    content::RenderFrameHost* render_frame_host,
    mojo::PendingReceiver<veloq::mojom::VeloqInteractionHost> receiver,
    base::SelfDeletingPassKey key)
    : content::DocumentService<veloq::mojom::VeloqInteractionHost>(
          *render_frame_host,
          std::move(receiver),
          key),
      config_store_(base::MakeRefCounted<VeloqInteractionConfigStore>(
          render_frame_host->GetBrowserContext()->GetPath())) {
}

VeloqInteractionHostImpl::~VeloqInteractionHostImpl() = default;

// static
void VeloqInteractionHostImpl::SetAiSelectionHandler(
    const AiSelectionHandler& handler) {
  *g_ai_selection_handler_ = handler;
}

content::WebContents* VeloqInteractionHostImpl::GetWebContents() const {
  return content::WebContents::FromRenderFrameHost(&render_frame_host());
}

void VeloqInteractionHostImpl::ExecuteGestureAction(
    const std::string& action) {
  content::WebContents* web_contents = GetWebContents();
  if (!web_contents)
    return;

  content::NavigationController& controller = web_contents->GetController();

  if (action == "back") {
    if (controller.CanGoBack())
      controller.GoBack();
  } else if (action == "forward") {
    if (controller.CanGoForward())
      controller.GoForward();
  } else if (action == "reload") {
    controller.Reload(content::ReloadType::NORMAL, true);
  } else if (action == "close_tab") {
    web_contents->Close();
  } else if (action == "new_tab") {
    web_contents->OpenURL(
        content::OpenURLParams(GURL("chrome://newtab"), content::Referrer(),
                               ui::mojom::WindowOpenDisposition::kNewForegroundTab,
                               ui::PAGE_TRANSITION_TYPED, false),
        {});
  } else if (action == "scroll_top") {
    content::RenderFrameHost* main_frame = web_contents->GetPrimaryMainFrame();
    main_frame->ExecuteJavaScriptInIsolatedWorld(
        u"window.scrollTo({ top: 0, left: 0, behavior: 'smooth' });",
        base::BindOnce([](base::Value result) {}),
        kVeloqIsolatedWorldId);
  }
}

void VeloqInteractionHostImpl::SendSelectionToAi(
    const std::string& selected_text,
    const std::string& task,
    const std::string& page_url) {
  if (!render_frame_host().IsActive() || !render_frame_host().HasTransientUserActivation() ||
      !render_frame_host().GetLastCommittedURL().SchemeIsHTTPOrHTTPS() ||
      selected_text.empty() || selected_text.size() > 32768 ||
      (task != "ask" && task != "summarize" && task != "explain" &&
       task != "hinglish" && task != "translate")) {
    return;
  }
  if (content::WebContents* contents = GetWebContents()) {
    std::string prompt;
    if (task == "explain") {
      prompt = "Explain clearly: " + selected_text;
    } else if (task == "summarize") {
      prompt = "Summarize concisely: " + selected_text;
    } else if (task == "translate") {
      prompt = "Translate to English: " + selected_text;
    } else if (task == "hinglish") {
      prompt = "Explain in simple Hinglish: " + selected_text;
    } else {
      prompt = selected_text;
    }
    GURL ai_url("https://www.google.com/search?udm=50&q=" +
                base::EscapeQueryParamValue(prompt, true));
    content::OpenURLParams params(
        ai_url, content::Referrer(),
        WindowOpenDisposition::kNewForegroundTab,
        ui::PAGE_TRANSITION_LINK, /*is_renderer_initiated=*/false);
    contents->OpenURL(params, /*navigation_handle_callback=*/{});
  }
}

void VeloqInteractionHostImpl::PeekLink(const std::string& spec) {
  GURL url(spec);
  if (render_frame_host().IsActive() && render_frame_host().HasTransientUserActivation() &&
      render_frame_host().GetLastCommittedURL().SchemeIsHTTPOrHTTPS() &&
      url.SchemeIsHTTPOrHTTPS() && GetAiSelectionHandler()) {
    GetAiSelectionHandler().Run(GetWebContents(), "peek", url);
  }
}

void VeloqInteractionHostImpl::CopyCleanText(const std::string& plain_text) {
  ui::ScopedClipboardWriter writer(ui::ClipboardBuffer::kCopyPaste);
  writer.WriteText(base::UTF8ToUTF16(plain_text));
}

void VeloqInteractionHostImpl::RequestInteractionConfig(
    const std::string& origin,
    RequestInteractionConfigCallback callback) {
  auto config = veloq::mojom::VeloqInteractionConfig::New();
  config->gestures_enabled = config_store_->gestures_enabled();
  config->selection_pill_enabled = config_store_->selection_pill_enabled();
  config->hover_preconnect_enabled = config_store_->hover_preconnect_enabled();
  config->smart_dark_enabled = config_store_->GetSmartDarkForOriginSync(
      ParseOrigin(origin));
  const auto& snippets_map = config_store_->GetSlashSnippetsSync();
  config->slash_snippets = base::flat_map<std::string, std::string>(
      snippets_map.begin(), snippets_map.end());
  auto NeedsVeloqAppearancePayload = [](const std::string& raw_url) -> bool {
    if (raw_url.empty()) return true;
    GURL u(raw_url);
    if (!u.is_valid()) return true;
    if (u.SchemeIs("chrome-error")) return true;
    const std::string h(u.host());
    return h == "google.com" || h.ends_with(".google.com") ||
           h.find(".google.") != std::string::npos || h.starts_with("google.");
  };

  if (NeedsVeloqAppearancePayload(origin)) {
    if (render_frame_host().GetBrowserContext()->IsOffTheRecord()) {
      const bool is_guest =
          render_frame_host().GetBrowserContext()->GetPath().BaseName().value() ==
          FILE_PATH_LITERAL("Guest Profile");
      if (is_guest) {
        config->veloq_theme = "frost";
        config->wallpaper_mode = "theme";
        config->wallpaper_accent.clear();
        config->wallpaper_is_dark = false;
        config->wallpaper_data_url.clear();
      } else {
        config->veloq_theme = "incognito";
        config->wallpaper_mode = "theme";
        config->wallpaper_accent.clear();
        config->wallpaper_is_dark = true;
        config->wallpaper_data_url.clear();
      }
    } else {
      LoadSyncedAppearance(
          render_frame_host().GetBrowserContext()->GetPath(),
          &config->veloq_theme, &config->wallpaper_mode,
          &config->wallpaper_accent, &config->wallpaper_is_dark,
          &config->wallpaper_data_url);
    }
  }
  std::move(callback).Run(std::move(config));
}

}  // namespace veloq
