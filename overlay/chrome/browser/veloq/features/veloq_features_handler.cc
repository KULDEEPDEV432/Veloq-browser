// Copyright 2026 The Veloq Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/veloq/features/veloq_features_handler.h"
#include "base/strings/string_util.h"
#include "base/json/json_reader.h"
#include "base/strings/escape.h"
#include "services/network/public/cpp/resource_request.h"
#include "services/network/public/cpp/simple_url_loader.h"

#include <tuple>
#include <utility>

#include "base/containers/flat_map.h"
#include "base/functional/bind.h"
#include "base/memory/ref_counted.h"
#include "base/process/process_metrics.h"
#include "base/supports_user_data.h"
#include "base/task/thread_pool.h"
#include "base/time/time.h"
#include "base/values.h"
#include "mojo/public/cpp/bindings/clone_traits.h"
#include "mojo/public/cpp/bindings/equals_traits.h"
#include "chrome/browser/veloq/veloq_shield_bridge.h"
#include "components/viz/common/frame_sinks/copy_output_result.h"
#include "content/public/browser/browser_context.h"
#include "content/public/browser/render_widget_host_view.h"
#include "content/public/browser/web_contents.h"
#include "net/base/url_util.h"
#include "services/network/public/cpp/shared_url_loader_factory.h"
#include "ui/gfx/geometry/rect.h"

namespace veloq {
namespace {
struct ProfileFeatures : base::SupportsUserData::Data {
  scoped_refptr<StateCache> state_cache = base::MakeRefCounted<StateCache>();
  VeloqClipboardService clipboard;
  VeloqAutopilotController autopilot;
};
constexpr char kProfileFeaturesKey[] = "veloq.profile.features";
}  // namespace

VeloqFeaturesHandler::VeloqFeaturesHandler(
    mojo::PendingReceiver<mojom::VeloqFeaturesHandler> receiver,
    content::WebContents* web_contents,
    scoped_refptr<network::SharedURLLoaderFactory> url_loader_factory,
    const base::FilePath& profile_path)
    : receiver_(this, std::move(receiver)),
      profile_path_(profile_path),
      web_contents_(web_contents),
      url_loader_factory_(std::move(url_loader_factory)) {
  auto* context = web_contents_->GetBrowserContext();
  auto* shared =
      static_cast<ProfileFeatures*>(context->GetUserData(kProfileFeaturesKey));
  if (!shared) {
    auto services = std::make_unique<ProfileFeatures>();
    shared = services.get();
    shared->clipboard.Init(profile_path);
    context->SetUserData(kProfileFeaturesKey, std::move(services));
  }
  state_cache_ = shared->state_cache;
  clipboard_service_ = &shared->clipboard;
  clipboard_service_->AddObserver(this);

  ocr_win_ = std::make_unique<VeloqOcrWin>();
  ai_bridge_ = std::make_unique<VeloqAiBridge>();

  autopilot_controller_ = &shared->autopilot;
  autopilot_controller_->AddObserver(this);

  audio_boost_ = std::make_unique<VeloqAudioBoost>();
  audio_boost_->AddObserver(this);
}

VeloqFeaturesHandler::~VeloqFeaturesHandler() {
  if (clipboard_service_) {
    clipboard_service_->RemoveObserver(this);
  }
  if (autopilot_controller_) {
    autopilot_controller_->RemoveObserver(this);
  }
  if (audio_boost_) {
    audio_boost_->RemoveObserver(this);
  }
}

void VeloqFeaturesHandler::SetBrowserDataProvider(
    std::unique_ptr<BrowserDataProvider> provider) {
  browser_data_provider_ = std::move(provider);
  browser_data_provider_->SetShieldPolling(observer_.is_bound());
}

void VeloqFeaturesHandler::SetObserver(
    mojo::PendingRemote<mojom::VeloqFeaturesObserver> observer) {
  observer_.reset();
  observer_.Bind(std::move(observer));
  last_clips_.reset();
  last_audio_.reset();
  if (browser_data_provider_) {
    browser_data_provider_->SetShieldPolling(true);
  }
  observer_.set_disconnect_handler(base::BindOnce(
      [](base::WeakPtr<VeloqFeaturesHandler> self) {
        if (self && self->browser_data_provider_) {
          self->browser_data_provider_->SetShieldPolling(false);
        }
      }, GetWeakPtr()));
}

// Real Downloads (content::DownloadManager + download::DownloadItem)
void VeloqFeaturesHandler::GetDownloads(GetDownloadsCallback callback) {
  if (browser_data_provider_) {
    browser_data_provider_->GetDownloads(std::move(callback));
  } else {
    std::move(callback).Run(std::vector<mojom::DownloadEntryPtr>());
  }
}

void VeloqFeaturesHandler::OpenDownload(const std::string& id,
                                        OpenDownloadCallback callback) {
  if (browser_data_provider_) {
    browser_data_provider_->OpenDownload(id, std::move(callback));
  } else {
    std::move(callback).Run(false);
  }
}

void VeloqFeaturesHandler::ShowInFolder(const std::string& id,
                                        ShowInFolderCallback callback) {
  if (browser_data_provider_) {
    browser_data_provider_->ShowInFolder(id, std::move(callback));
  } else {
    std::move(callback).Run(false);
  }
}

void VeloqFeaturesHandler::CancelDownload(const std::string& id,
                                          CancelDownloadCallback callback) {
  if (browser_data_provider_) {
    browser_data_provider_->CancelDownload(id, std::move(callback));
  } else {
    std::move(callback).Run(false);
  }
}

void VeloqFeaturesHandler::PauseDownload(const std::string& id,
                                         PauseDownloadCallback callback) {
  if (browser_data_provider_) {
    browser_data_provider_->PauseDownload(id, std::move(callback));
  } else {
    std::move(callback).Run(false);
  }
}

void VeloqFeaturesHandler::ResumeDownload(const std::string& id,
                                          ResumeDownloadCallback callback) {
  if (browser_data_provider_) {
    browser_data_provider_->ResumeDownload(id, std::move(callback));
  } else {
    std::move(callback).Run(false);
  }
}

void VeloqFeaturesHandler::ClearFinishedDownloads(
    ClearFinishedDownloadsCallback callback) {
  if (browser_data_provider_) {
    browser_data_provider_->ClearFinishedDownloads(std::move(callback));
  } else {
    std::move(callback).Run(false);
  }
}

// Real History (history::HistoryService)
void VeloqFeaturesHandler::GetHistory(const std::string& query,
                                      int32_t max_count,
                                      GetHistoryCallback callback) {
  if (browser_data_provider_) {
    browser_data_provider_->GetHistory(query, max_count, std::move(callback));
  } else {
    std::move(callback).Run(std::vector<mojom::HistoryEntryPtr>());
  }
}

void VeloqFeaturesHandler::DeleteHistoryUrl(const std::string& url,
                                            DeleteHistoryUrlCallback callback) {
  if (browser_data_provider_) {
    browser_data_provider_->DeleteHistoryUrl(url, std::move(callback));
  } else {
    std::move(callback).Run(false);
  }
}

void VeloqFeaturesHandler::ClearRecentHistory(
    ClearRecentHistoryCallback callback) {
  if (browser_data_provider_) {
    browser_data_provider_->ClearRecentHistory(std::move(callback));
  } else {
    std::move(callback).Run(false);
  }
}

// Real Veloq Shield Stats
void VeloqFeaturesHandler::GetShieldStats(GetShieldStatsCallback callback) {
  if (browser_data_provider_) {
    browser_data_provider_->GetShieldStats(std::move(callback));
  } else {
    auto stats = mojom::ShieldStats::New();
    stats->mode = "Auto";
    std::move(callback).Run(std::move(stats));
  }
}

void VeloqFeaturesHandler::SetShieldLevel(int32_t level,
                                          SetShieldLevelCallback callback) {
  if (browser_data_provider_) {
    browser_data_provider_->SetShieldLevel(level, std::move(callback));
  } else {
    std::move(callback).Run(false);
  }
}

void VeloqFeaturesHandler::SetSafePayMode(bool enable,
                                          SetSafePayModeCallback callback) {
  if (browser_data_provider_) {
    browser_data_provider_->SetSafePayMode(enable, std::move(callback));
  } else {
    std::move(callback).Run(false);
  }
}

void VeloqFeaturesHandler::WhitelistDomain(const std::string& domain,
                                           WhitelistDomainCallback callback) {
  if (browser_data_provider_) {
    browser_data_provider_->WhitelistDomain(domain, std::move(callback));
  } else {
    std::move(callback).Run(false);
  }
}

void VeloqFeaturesHandler::GetWhitelistedDomains(
    GetWhitelistedDomainsCallback callback) {
  std::move(callback).Run(veloq::GetWhitelistedDomains());
}

void VeloqFeaturesHandler::RemoveWhitelistedDomain(
    const std::string& domain,
    RemoveWhitelistedDomainCallback callback) {
  std::move(callback).Run(veloq::RemoveWhitelistedDomain(domain));
}

// ClipVault CRUD & Queue
void VeloqFeaturesHandler::GetClips(GetClipsCallback callback) {
  std::move(callback).Run(clipboard_service_->GetClips());
}

void VeloqFeaturesHandler::DeleteClip(const std::string& id,
                                      DeleteClipCallback callback) {
  std::move(callback).Run(clipboard_service_->DeleteClip(id));
}

void VeloqFeaturesHandler::ClearClips(ClearClipsCallback callback) {
  std::move(callback).Run(clipboard_service_->ClearClips());
}

void VeloqFeaturesHandler::TogglePinClip(const std::string& id,
                                         TogglePinClipCallback callback) {
  std::move(callback).Run(clipboard_service_->TogglePinClip(id));
}

void VeloqFeaturesHandler::ToggleQueueClip(const std::string& id,
                                           ToggleQueueClipCallback callback) {
  std::move(callback).Run(clipboard_service_->ToggleQueueClip(id));
}

void VeloqFeaturesHandler::PasteMergedQueue(PasteMergedQueueCallback callback) {
  std::move(callback).Run(clipboard_service_->PasteMergedQueue());
}

void VeloqFeaturesHandler::ClearQueue(ClearQueueCallback callback) {
  std::move(callback).Run(clipboard_service_->ClearQueue());
}

void VeloqFeaturesHandler::SanitizeAndCopyUrl(
    const std::string& raw_url,
    SanitizeAndCopyUrlCallback callback) {
  std::move(callback).Run(clipboard_service_->SanitizeAndCopyUrl(raw_url));
}

// WinRT Region OCR
void VeloqFeaturesHandler::TriggerRegionOcr(int32_t x,
                                            int32_t y,
                                            int32_t width,
                                            int32_t height,
                                            TriggerRegionOcrCallback callback) {
  auto* page = ActivePage();
  if (!page || !page->GetRenderWidgetHostView() || width <= 0 || height <= 0) {
    auto res = mojom::OcrResult::New();
    res->text = "Active webpage view surface not accessible.";
    res->language = "unknown";
    res->duration_ms = 0;
    res->success = false;
    std::move(callback).Run(std::move(res));
    return;
  }

  content::RenderWidgetHostView* view = page->GetRenderWidgetHostView();
  gfx::Rect copy_rect(x, y, width, height);

  view->CopyFromSurface(
      copy_rect, copy_rect.size(), base::TimeDelta(),
      base::BindOnce(&VeloqFeaturesHandler::OnSurfaceCopyCompleted,
                     weak_factory_.GetWeakPtr(), std::move(callback)));
}

void VeloqFeaturesHandler::OnSurfaceCopyCompleted(
    TriggerRegionOcrCallback callback,
    const content::CopyFromSurfaceResult& result) {
  if (!result.has_value()) {
    auto res = mojom::OcrResult::New();
    res->text = "Failed to copy pixel buffer from page surface.";
    res->language = "unknown";
    res->duration_ms = 0;
    res->success = false;
    std::move(callback).Run(std::move(res));
    return;
  }

  const viz::CopyOutputBitmapWithMetadata& bitmap_with_metadata =
      result.value();
  const SkBitmap& bitmap = bitmap_with_metadata.bitmap;

  if (bitmap.drawsNothing()) {
    auto res = mojom::OcrResult::New();
    res->text = "Failed to copy pixel buffer from page surface.";
    res->language = "unknown";
    res->duration_ms = 0;
    res->success = false;
    std::move(callback).Run(std::move(res));
    return;
  }

  ocr_win_->RecognizeFromBitmap(
      bitmap, base::BindOnce(
                  [](base::WeakPtr<VeloqFeaturesHandler> self,
                     TriggerRegionOcrCallback cb, mojom::OcrResultPtr result) {
                    if (self && self->observer_) {
                      self->observer_->OnOcrCompleted(result.Clone());
                    }
                    std::move(cb).Run(std::move(result));
                  },
                  weak_factory_.GetWeakPtr(), std::move(callback)));
}

// Multi-AI Bridge
void VeloqFeaturesHandler::GetPageDigest(const std::string& task_type,
                                         GetPageDigestCallback callback) {
  ai_bridge_->GetPageDigest(ActivePage(), task_type, std::move(callback));
}

void VeloqFeaturesHandler::QueryLocalOllama(const std::string& model,
                                            const std::string& prompt,
                                            QueryLocalOllamaCallback callback) {
  ai_bridge_->QueryLocalOllama(url_loader_factory_, model, prompt,
                               std::move(callback));
}

void VeloqFeaturesHandler::QueryAi(const std::string& provider,
                                   const std::string& prompt,
                                   QueryAiCallback callback) {
  GetVeloqPrefs(base::BindOnce(
      [](base::WeakPtr<VeloqFeaturesHandler> self, std::string provider,
         std::string prompt, QueryAiCallback cb,
         const base::flat_map<std::string, std::string>& stored) {
        auto prefs = stored;
        if (!self) {
          return;
        }
        if (provider.empty()) {
          provider = prefs["aiProvider"];
        }
        if (provider.empty() || provider == "free" ||
            ((provider == "gemini" || provider == "openai") &&
             prefs[provider + "ApiKey"].empty())) {
          self->OpenUrl(VeloqAiBridge::GetAiHandoffUrl("free", prompt), true,
                        base::BindOnce([](QueryAiCallback reply, bool opened) {
                          std::move(reply).Run(opened, opened ? "Opened Google AI Mode in a new tab."
                                                              : "Could not open Google AI Mode.");
                        }, std::move(cb)));
          return;
        }
        self->ai_bridge_->Query(
            self->url_loader_factory_, provider, prefs[provider + "Model"],
            prefs[provider + "ApiKey"], prefs[provider + "BaseUrl"], prompt,
            std::move(cb));
      },
      GetWeakPtr(), provider, prompt, std::move(callback)));
}

void VeloqFeaturesHandler::GetAiHandoffUrl(const std::string& provider,
                                           const std::string& prompt,
                                           GetAiHandoffUrlCallback callback) {
  std::move(callback).Run(VeloqAiBridge::GetAiHandoffUrl(provider, prompt));
}

// Autopilot
void VeloqFeaturesHandler::SetAutopilotMode(const std::string& mode,
                                            SetAutopilotModeCallback callback) {
  autopilot_controller_->SetMode(mode);
  autopilot_controller_->GetState(std::move(callback));
}

void VeloqFeaturesHandler::GetAutopilotState(
    GetAutopilotStateCallback callback) {
  autopilot_controller_->GetState(std::move(callback));
}

void VeloqFeaturesHandler::SetFocusBlocklist(
    const std::vector<std::string>& domains,
    SetFocusBlocklistCallback callback) {
  autopilot_controller_->SetFocusBlocklist(domains);
  std::move(callback).Run(true);
}

void VeloqFeaturesHandler::GetFocusBlocklist(
    GetFocusBlocklistCallback callback) {
  std::move(callback).Run(autopilot_controller_->GetFocusBlocklist());
}

void VeloqFeaturesHandler::StartFocusSession(
    int32_t duration_minutes,
    StartFocusSessionCallback callback) {
  std::move(callback).Run(
      autopilot_controller_->StartFocusSession(duration_minutes));
}

void VeloqFeaturesHandler::StopFocusSession(StopFocusSessionCallback callback) {
  std::move(callback).Run(autopilot_controller_->StopFocusSession());
}

// Audio Booster
void VeloqFeaturesHandler::GetTabAudioList(GetTabAudioListCallback callback) {
  SyncAudioTabs();
  std::move(callback).Run(audio_boost_->GetTabAudioList());
}

void VeloqFeaturesHandler::SetTabAudioGain(int32_t tab_id,
                                           int32_t gain_percent,
                                           SetTabAudioGainCallback callback) {
  SyncAudioTabs();
  std::move(callback).Run(audio_boost_->SetTabAudioGain(tab_id, gain_percent));
}

void VeloqFeaturesHandler::SetTabAudioMute(int32_t tab_id,
                                           bool mute,
                                           SetTabAudioMuteCallback callback) {
  SyncAudioTabs();
  std::move(callback).Run(audio_boost_->SetTabAudioMute(tab_id, mute));
}

// System Metrics
void VeloqFeaturesHandler::GetLiveSystemMetrics(
    GetLiveSystemMetricsCallback callback) {
  base::ThreadPool::PostTaskAndReplyWithResult(
      FROM_HERE, {base::MayBlock(), base::TaskPriority::USER_VISIBLE},
      base::BindOnce([] {
        auto metrics = base::ProcessMetrics::CreateCurrentProcessMetrics();

        uint64_t ram_used_mb = 0;
        if (auto mem = metrics->GetMemoryInfo(); mem.has_value()) {
          ram_used_mb = mem->resident_set_bytes / (1024 * 1024);
        }

        uint64_t ram_total_mb = 0;
        base::SystemMemoryInfo sys_mem_info;
        if (base::GetSystemMemoryInfo(&sys_mem_info)) {
          ram_total_mb = static_cast<uint64_t>(sys_mem_info.total.InMiB());
        }

        double cpu_percent = 0.0;
        if (auto cpu = metrics->GetPlatformIndependentCPUUsage();
            cpu.has_value()) {
          cpu_percent = *cpu;
        }

        return std::make_tuple(ram_used_mb, ram_total_mb, cpu_percent);
      }),
      std::move(callback));
}

// Web Search (DuckDuckGo HTML + Instant Answer)
void VeloqFeaturesHandler::SearchWeb(
    const std::string& query,
    SearchWebCallback callback) {
  if (query.empty() || !url_loader_factory_) {
    std::move(callback).Run({}, "", "", "");
    return;
  }

  struct SearchFetchState {
    std::vector<mojom::VeloqSearchResultPtr> results;
    std::string instant_title;
    std::string instant_summary;
    std::string instant_url;
    SearchWebCallback callback;
    int pending = 2;
  };

  auto state = base::MakeRefCounted<base::RefCountedData<SearchFetchState>>();
  state->data.callback = std::move(callback);

  auto encoded = base::EscapeQueryParamValue(query, true);
  GURL instant_gurl("https://api.duckduckgo.com/?q=" + encoded +
                    "&format=json&no_html=1&skip_disambig=1");
  GURL html_gurl("https://www.bing.com/search?format=rss&q=" + encoded);

  net::NetworkTrafficAnnotationTag annotation =
      net::DefineNetworkTrafficAnnotation("veloq_web_search", R"(
        semantics {
          sender: "Veloq Search"
          description: "Fetches search results and instant answers for Veloq Search."
          trigger: "User performs a search in Veloq."
          data: "User search query."
          destination: OTHER
        }
        policy {
          cookies_allowed: NO
          setting: "User-initiated search."
        }
      )");

  auto finish_if_ready = [](scoped_refptr<base::RefCountedData<SearchFetchState>> st) {
    if (--st->data.pending > 0) {
      return;
    }
    auto cb = std::move(st->data.callback);
    if (cb) {
      std::move(cb).Run(std::move(st->data.results),
                        std::move(st->data.instant_title),
                        std::move(st->data.instant_summary),
                        std::move(st->data.instant_url));
    }
  };

  // 1. Fetch Instant Answer JSON
  {
    auto req = std::make_unique<network::ResourceRequest>();
    req->url = instant_gurl;
    req->credentials_mode = network::mojom::CredentialsMode::kOmit;
    req->redirect_mode = network::mojom::RedirectMode::kFollow;
    auto loader = network::SimpleURLLoader::Create(std::move(req), annotation);
    loader->SetTimeoutDuration(base::Seconds(2));
    auto* raw_loader = loader.get();
    raw_loader->DownloadToString(
        url_loader_factory_.get(),
        base::BindOnce(
            [](scoped_refptr<base::RefCountedData<SearchFetchState>> st,
               void (*done_fn)(scoped_refptr<base::RefCountedData<SearchFetchState>>),
               std::unique_ptr<network::SimpleURLLoader> keep_alive,
               std::optional<std::string> body) {
              if (body && !body->empty()) {
                auto json = base::JSONReader::Read(*body, base::JSON_PARSE_RFC);
                if (json && json->is_dict()) {
                  const auto& dict = json->GetDict();
                  if (const auto* heading = dict.FindString("Heading")) {
                    st->data.instant_title = *heading;
                  }
                  if (const auto* text = dict.FindString("AbstractText");
                      text && !text->empty()) {
                    st->data.instant_summary = *text;
                  } else if (const auto* ans = dict.FindString("Answer");
                             ans && !ans->empty()) {
                    st->data.instant_summary = *ans;
                  }
                  if (const auto* abs_url = dict.FindString("AbstractURL")) {
                    st->data.instant_url = *abs_url;
                  }
                }
              }
              done_fn(std::move(st));
            },
            state, +finish_if_ready, std::move(loader)),
        512 * 1024);
  }

  // 2. Fetch Organic Web Results HTML
  {
    auto req = std::make_unique<network::ResourceRequest>();
    req->url = html_gurl;
    req->credentials_mode = network::mojom::CredentialsMode::kOmit;
    req->redirect_mode = network::mojom::RedirectMode::kFollow;
    req->headers.SetHeader(
        "User-Agent",
        "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 "
        "(KHTML, like Gecko) Chrome/130.0.0.0 Safari/537.36");
    auto loader = network::SimpleURLLoader::Create(std::move(req), annotation);
    loader->SetTimeoutDuration(base::Seconds(5));
    auto* raw_loader = loader.get();
    raw_loader->DownloadToString(
        url_loader_factory_.get(),
        base::BindOnce(
            [](scoped_refptr<base::RefCountedData<SearchFetchState>> st,
               void (*done_fn)(scoped_refptr<base::RefCountedData<SearchFetchState>>),
               std::unique_ptr<network::SimpleURLLoader> keep_alive,
               std::optional<std::string> body) {
              auto clean_html = [](std::string_view raw) -> std::string {
                std::string out;
                out.reserve(raw.size());
                bool in_tag = false;
                for (char c : raw) {
                  if (c == '<') {
                    in_tag = true;
                  } else if (c == '>') {
                    in_tag = false;
                  } else if (!in_tag) {
                    out.push_back(c);
                  }
                }
                base::ReplaceSubstringsAfterOffset(&out, 0, "&amp;", "&");
                base::ReplaceSubstringsAfterOffset(&out, 0, "&quot;", "\"");
                base::ReplaceSubstringsAfterOffset(&out, 0, "&#x27;", "'");
                base::ReplaceSubstringsAfterOffset(&out, 0, "&#39;", "'");
                base::ReplaceSubstringsAfterOffset(&out, 0, "&lt;", "<");
                base::ReplaceSubstringsAfterOffset(&out, 0, "&gt;", ">");
                base::ReplaceSubstringsAfterOffset(&out, 0, "&nbsp;", " ");
                return std::string(base::TrimWhitespaceASCII(out, base::TRIM_ALL));
              };

              if (body && !body->empty()) {
                const std::string& xml = *body;
                auto extract_tag = [](std::string_view block,
                                      std::string_view open_tag,
                                      std::string_view close_tag) -> std::string {
                  size_t s = block.find(open_tag);
                  if (s == std::string_view::npos) return {};
                  s += open_tag.size();
                  size_t e = block.find(close_tag, s);
                  if (e == std::string_view::npos) return {};
                  std::string val(block.substr(s, e - s));
                  if (base::StartsWith(val, "<![CDATA[") &&
                      base::EndsWith(val, "]]>")) {
                    val = val.substr(9, val.size() - 12);
                  }
                  return val;
                };
                size_t scan_pos = 0;
                while (st->data.results.size() < 12) {
                  size_t item_start = xml.find("<item>", scan_pos);
                  if (item_start == std::string::npos) break;
                  size_t item_end = xml.find("</item>", item_start);
                  if (item_end == std::string::npos) break;
                  size_t a_end = item_end;
                  scan_pos = item_end + 7;
                  std::string_view rss_item = std::string_view(xml).substr(item_start, item_end - item_start);
                  std::string res_title =
                      clean_html(extract_tag(rss_item, "<title>", "</title>"));
                  std::string res_url =
                      clean_html(extract_tag(rss_item, "<link>", "</link>"));
                  std::string res_snippet = clean_html(
                      extract_tag(rss_item, "<description>", "</description>"));

                  if (!res_url.empty() && !res_title.empty() &&
                      (base::StartsWith(res_url, "http://") ||
                       base::StartsWith(res_url, "https://"))) {
                    auto item = mojom::VeloqSearchResult::New();
                  item->title = res_title;
                  item->url = res_url;
                  item->snippet = res_snippet;
                  item->favicon = std::string();
                    st->data.results.push_back(std::move(item));
                  }
                  scan_pos = a_end + 4;
                }
              }
              done_fn(std::move(st));
            },
            state, +finish_if_ready, std::move(loader)),
        1024 * 1024);
  }
}
void VeloqFeaturesHandler::OnClipboardVaultUpdated() {
  clips_dirty_ = true;
  ScheduleObserverUpdate();
}

void VeloqFeaturesHandler::OnAutopilotStateChanged(
    const mojom::AutopilotState& state) {
  if (observer_) {
    observer_->OnAutopilotStateChanged(state.Clone());
  }
}

void VeloqFeaturesHandler::OnTabAudioListChanged() {
  audio_dirty_ = true;
  ScheduleObserverUpdate();
}

void VeloqFeaturesHandler::ScheduleObserverUpdate() {
  if (observer_ && observer_.is_connected() && !observer_timer_.IsRunning()) {
    observer_timer_.Start(FROM_HERE, base::Seconds(3), this,
                          &VeloqFeaturesHandler::FlushObserverUpdates);
  }
}

void VeloqFeaturesHandler::FlushObserverUpdates() {
  if (!observer_ || !observer_.is_connected()) {
    return;
  }
  if (std::exchange(clips_dirty_, false)) {
    auto clips = clipboard_service_->GetClips();
    if (!last_clips_ || !mojo::Equals(*last_clips_, clips)) {
      last_clips_ = mojo::Clone(clips);
      observer_->OnClipboardUpdated(std::move(clips));
    }
  }
  if (std::exchange(audio_dirty_, false)) {
    auto audios = audio_boost_->GetTabAudioList();
    if (!last_audio_ || !mojo::Equals(*last_audio_, audios)) {
      last_audio_ = mojo::Clone(audios);
      observer_->OnTabAudioChanged(std::move(audios));
    }
  }
}

void VeloqFeaturesHandler::OnDownloadsUpdated(
    const std::vector<mojom::DownloadEntryPtr>& downloads) {
  if (observer_) {
    std::vector<mojom::DownloadEntryPtr> copies;
    copies.reserve(downloads.size());
    for (const auto& item : downloads) {
      copies.push_back(item.Clone());
    }
    observer_->OnDownloadsUpdated(std::move(copies));
  }
}

void VeloqFeaturesHandler::OnShieldStatsUpdated(
    const mojom::ShieldStats& stats) {
  if (observer_) {
    observer_->OnShieldStatsUpdated(stats.Clone());
  }
}

}  // namespace veloq
