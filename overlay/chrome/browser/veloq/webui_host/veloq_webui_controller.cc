// Copyright 2026 The Veloq Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/veloq/webui_host/veloq_webui_controller.h"

#include <utility>

#include "base/containers/span.h"
#include "base/functional/bind.h"
#include "base/memory/ref_counted_memory.h"
#include "base/task/thread_pool.h"
#include "base/time/time.h"
#include "net/base/url_util.h"
#include "net/traffic_annotation/network_traffic_annotation.h"
#include "services/data_decoder/public/cpp/decode_image.h"
#include "services/network/public/cpp/resource_request.h"
#include "services/network/public/cpp/shared_url_loader_factory.h"
#include "services/network/public/cpp/simple_url_loader.h"
#include "ui/gfx/codec/png_codec.h"
#include "chrome/browser/history/history_service_factory.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/veloq/webui_host/grit/veloq_webui_resources.h"
#include "chrome/browser/veloq/webui_host/grit/veloq_webui_resources_map.h"
#include "chrome/browser/veloq/webui_host/veloq_browser_data_provider.h"
#include "components/history/core/browser/history_service.h"
#include "components/keyed_service/core/service_access_type.h"
#include "content/public/browser/browser_context.h"
#include "content/public/browser/download_manager.h"
#include "content/public/browser/storage_partition.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/web_ui.h"
#include "content/public/browser/web_ui_data_source.h"
#include "services/network/public/mojom/content_security_policy.mojom.h"
#include "url/gurl.h"

#include <array>
#include "base/files/file_path.h"
#include "base/files/file_util.h"
#include "base/memory/ref_counted_memory.h"
#include "base/task/thread_pool.h"
#include "build/build_config.h"
#if BUILDFLAG(IS_WIN)
#include <windows.h>
#undef LoadImage
#undef GetClassName
#undef GetObject
#endif
namespace veloq {
namespace {

using ImageCallback = content::WebUIDataSource::GotDataCallback;

void OnNewsImageDecoded(ImageCallback callback, const SkBitmap& bitmap) {
  if (bitmap.drawsNothing()) {
    std::move(callback).Run(nullptr);
    return;
  }
  base::ThreadPool::PostTaskAndReplyWithResult(
      FROM_HERE, {base::TaskPriority::USER_VISIBLE},
      base::BindOnce([](SkBitmap image) -> scoped_refptr<base::RefCountedMemory> {
        auto png = gfx::PNGCodec::EncodeBGRASkBitmap(image, false);
        return png ? base::MakeRefCounted<base::RefCountedBytes>(std::move(*png))
                   : nullptr;
      }, bitmap),
      std::move(callback));
}

void LoadNewsImage(scoped_refptr<network::SharedURLLoaderFactory> factory,
                   const std::string& path, ImageCallback callback) {
  std::string spec;
  net::GetValueForKeyInQuery(GURL("chrome://veloq-newtab/" + path), "u", &spec);
  const GURL url(spec);
  if (!url.SchemeIs("https") || url.has_port() || url.has_username() ||
      url.has_password() || url.host() != "ichef.bbci.co.uk") {
    std::move(callback).Run(nullptr);
    return;
  }
  constexpr auto annotation = net::DefineNetworkTrafficAnnotation(
      "veloq_discover_thumbnail", R"(
      semantics { sender: "Veloq Discover" description: "Fetches a BBC news thumbnail."
        trigger: "A Discover card becomes visible." data: "Article thumbnail URL."
        destination: WEBSITE }
      policy { cookies_allowed: NO setting: "Discover feed visibility."
        policy_exception_justification: "No enterprise policy." })");
  auto request = std::make_unique<network::ResourceRequest>();
  request->url = url;
  request->credentials_mode = network::mojom::CredentialsMode::kOmit;
  request->redirect_mode = network::mojom::RedirectMode::kError;
  auto loader = network::SimpleURLLoader::Create(std::move(request), annotation);
  auto* pending = loader.get();
  pending->SetTimeoutDuration(base::Seconds(8));
  pending->DownloadToString(factory.get(), base::BindOnce(
      [](std::unique_ptr<network::SimpleURLLoader>, ImageCallback cb,
         std::optional<std::string> body) {
        if (!body || body->empty()) {
          std::move(cb).Run(nullptr);
          return;
        }
        data_decoder::DecodeImageIsolated(base::as_byte_span(*body),
            data_decoder::mojom::ImageCodec::kDefault, true, 4 * 1024 * 1024,
            gfx::Size(), base::BindOnce(&OnNewsImageDecoded, std::move(cb)));
      }, std::move(loader), std::move(callback)), 2 * 1024 * 1024);
}

}  // namespace

bool VeloqUIConfig::IsWebUIEnabled(content::BrowserContext* context) {
  auto* profile = Profile::FromBrowserContext(context);
  return profile && !profile->ShutdownStarted() && profile->IsRegularProfile();
}

WEB_UI_CONTROLLER_TYPE_IMPL(VeloqWebUIController)

VeloqWebUIController::VeloqWebUIController(content::WebUI* web_ui,
                                           const GURL& url)
    : ui::MojoWebUIController(web_ui, /*enable_chrome_send=*/false) {
  SetupWebUIDataSource(web_ui, std::string(url.host()));
}

VeloqWebUIController::~VeloqWebUIController() = default;

void VeloqWebUIController::BindInterface(
    mojo::PendingReceiver<mojom::VeloqFeaturesHandler> receiver) {
  VLOG(1) << "VeloqFeaturesHandler bound for "
          << web_ui()->GetWebContents()->GetLastCommittedURL().host();
  content::WebContents* contents = web_ui()->GetWebContents();
  Profile* profile = Profile::FromBrowserContext(contents->GetBrowserContext());

  if (!profile || profile->ShutdownStarted() || !profile->IsRegularProfile()) {
    return;
  }
  auto url_loader_factory = profile->GetDefaultStoragePartition()
                                ->GetURLLoaderFactoryForBrowserProcess();

  features_handler_ = std::make_unique<VeloqFeaturesHandler>(
      std::move(receiver), contents, std::move(url_loader_factory),
      profile->GetPath());

  content::DownloadManager* download_manager = profile->GetDownloadManager();
  history::HistoryService* history_service =
      HistoryServiceFactory::GetForProfile(profile,
                                           ServiceAccessType::EXPLICIT_ACCESS);

  auto provider = std::make_unique<VeloqBrowserDataProvider>(download_manager,
                                                             history_service);

  // Wire live updates from provider directly to features handler's Mojo
  // observer
  provider->SetDownloadsUpdatedCallback(
      base::BindRepeating(&VeloqFeaturesHandler::OnDownloadsUpdated,
                          features_handler_->GetWeakPtr()));
  provider->SetShieldStatsUpdatedCallback(
      base::BindRepeating(&VeloqFeaturesHandler::OnShieldStatsUpdated,
                          features_handler_->GetWeakPtr()));

  features_handler_->SetBrowserDataProvider(std::move(provider));
}

scoped_refptr<base::RefCountedMemory> ReadWindowsDesktopWallpaper() {
#if BUILDFLAG(IS_WIN)
  std::string bytes;
  std::array<wchar_t, MAX_PATH> appdata_buf{};
  const DWORD appdata_len = ::GetEnvironmentVariableW(
      L"APPDATA", appdata_buf.data(), static_cast<DWORD>(appdata_buf.size()));
  if (appdata_len > 0 && appdata_len < appdata_buf.size()) {
    const base::FilePath transcoded =
        base::FilePath(std::wstring(appdata_buf.data(), appdata_len))
            .Append(L"Microsoft")
            .Append(L"Windows")
            .Append(L"Themes")
            .Append(L"TranscodedWallpaper");
    if (base::ReadFileToString(transcoded, &bytes) && !bytes.empty()) {
      return base::MakeRefCounted<base::RefCountedString>(std::move(bytes));
    }
  }
  std::array<wchar_t, MAX_PATH> wp_buf{};
  if (::SystemParametersInfoW(SPI_GETDESKWALLPAPER,
                              static_cast<UINT>(wp_buf.size()), wp_buf.data(),
                              0) &&
      wp_buf[0] != L'\0') {
    if (base::ReadFileToString(base::FilePath(wp_buf.data()), &bytes) &&
        !bytes.empty()) {
      return base::MakeRefCounted<base::RefCountedString>(std::move(bytes));
    }
  }
#endif
  return nullptr;
}

void HandleNewTabMediaRequest(
    scoped_refptr<network::SharedURLLoaderFactory> factory,
    const std::string& path,
    content::WebUIDataSource::GotDataCallback callback) {
  if (path.starts_with("desktop-wallpaper.jpg")) {
    base::ThreadPool::PostTaskAndReplyWithResult(
        FROM_HERE, {base::MayBlock(), base::TaskPriority::USER_VISIBLE},
        base::BindOnce(&ReadWindowsDesktopWallpaper), std::move(callback));
    return;
  }
  LoadNewsImage(std::move(factory), path, std::move(callback));
}
void VeloqWebUIController::SetupWebUIDataSource(content::WebUI* web_ui,
                                                const std::string& host) {
  Profile* profile = Profile::FromBrowserContext(
      web_ui->GetWebContents()->GetBrowserContext());
  content::WebUIDataSource* source =
      content::WebUIDataSource::CreateAndAdd(profile, host);

  // Clean WebUI Content Security Policy
  source->OverrideContentSecurityPolicy(
      network::mojom::CSPDirectiveName::ScriptSrc,
      "script-src chrome://resources 'self';");
  source->OverrideContentSecurityPolicy(
      network::mojom::CSPDirectiveName::StyleSrc,
      "style-src chrome://resources 'self' 'unsafe-inline';");

  source->OverrideContentSecurityPolicy(
      network::mojom::CSPDirectiveName::TrustedTypes, "trusted-types default;");
  source->OverrideContentSecurityPolicy(
      network::mojom::CSPDirectiveName::ImgSrc,
      "img-src chrome://resources data: blob: 'self';");

  // Add all packaged GRIT resources
  source->AddResourcePaths(base::span(kVeloqWebuiResources));

  source->AddResourcePath("favicon.ico", IDR_VELOQ_FAVICON);
  source->AddResourcePath("veloq_favicon.png", IDR_VELOQ_FAVICON);

  // Shared assets convenience mappings
  source->AddResourcePath("shared/veloq_bridge.js", IDR_VELOQ_SHARED_BRIDGE_JS);
  source->AddResourcePath("shared/theme.css", IDR_VELOQ_SHARED_THEME_CSS);
  source->AddResourcePath("shared/motion.js", IDR_VELOQ_SHARED_MOTION_JS);

  // Map subfolder assets and flat relative URLs for subpages
  source->AddResourcePath("newtab.css", IDR_VELOQ_NEWTAB_CSS);
  source->AddResourcePath("newtab.js", IDR_VELOQ_NEWTAB_JS);
  source->AddResourcePath("search.css", IDR_VELOQ_SEARCH_CSS);
  source->AddResourcePath("search.js", IDR_VELOQ_SEARCH_JS);
  source->AddResourcePath("downloads.css", IDR_VELOQ_DOWNLOADS_CSS);
  source->AddResourcePath("downloads.js", IDR_VELOQ_DOWNLOADS_JS);
  source->AddResourcePath("history.css", IDR_VELOQ_HISTORY_CSS);
  source->AddResourcePath("history.js", IDR_VELOQ_HISTORY_JS);
  source->AddResourcePath("clipvault.css", IDR_VELOQ_CLIPVAULT_CSS);
  source->AddResourcePath("clipvault.js", IDR_VELOQ_CLIPVAULT_JS);
  source->AddResourcePath("ai_panel.css", IDR_VELOQ_AI_PANEL_CSS);
  source->AddResourcePath("ai_panel.js", IDR_VELOQ_AI_PANEL_JS);
  source->AddResourcePath("command_palette.css", IDR_VELOQ_COMMAND_PALETTE_CSS);
  source->AddResourcePath("command_palette.js", IDR_VELOQ_COMMAND_PALETTE_JS);

  // Set default page resource based on host
  if (host == "veloq-newtab" || host == "newtab") {
    source->SetRequestFilter(
        base::BindRepeating([](const std::string& path) {
          return path.starts_with("news-img.png?") || path.starts_with("desktop-wallpaper.jpg");
        }),
        base::BindRepeating(&HandleNewTabMediaRequest, profile->GetDefaultStoragePartition()
                                              ->GetURLLoaderFactoryForBrowserProcess()));
    source->SetDefaultResource(IDR_VELOQ_NEWTAB_INDEX_HTML);
  } else if (host == "veloq-downloads" || host == "downloads") {
    source->SetDefaultResource(IDR_VELOQ_DOWNLOADS_INDEX_HTML);
  } else if (host == "veloq-history" || host == "history") {
    source->SetDefaultResource(IDR_VELOQ_HISTORY_INDEX_HTML);
  } else if (host == "veloq-clipvault" || host == "clipvault") {
    source->SetDefaultResource(IDR_VELOQ_CLIPVAULT_INDEX_HTML);
  } else if (host == "veloq-ai" || host == "ai") {
    source->SetDefaultResource(IDR_VELOQ_AI_PANEL_INDEX_HTML);
  } else if (host == "veloq-palette" || host == "palette") {
    source->SetDefaultResource(IDR_VELOQ_COMMAND_PALETTE_INDEX_HTML);
  } else if (host == "veloq-search" || host == "search") {
    source->SetDefaultResource(IDR_VELOQ_SEARCH_INDEX_HTML);
  } else {
    source->SetDefaultResource(IDR_VELOQ_NEWTAB_INDEX_HTML);
  }
}

}  // namespace veloq
