// Copyright 2026 The Veloq Authors
#include "base/base64.h"
#include "base/files/file_util.h"
#include "base/files/important_file_writer.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/utf_string_conversions.h"
#include "base/task/thread_pool.h"
#include "base/uuid.h"
#include "chrome/app/chrome_command_ids.h"
#include "chrome/browser/bookmarks/bookmark_model_factory.h"
#include "chrome/browser/download/download_prefs.h"
#include "chrome/browser/performance_manager/policies/discard_eligibility_policy.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/resource_coordinator/tab_lifecycle_unit_external.h"
#include "chrome/browser/ui/browser_commands.h"
#include "chrome/browser/ui/webui/webui_embedding_context.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/veloq/veloq_palette_overlay.h"
#include "chrome/browser/veloq/features/veloq_features_handler.h"
#include "chrome/common/chrome_isolated_world_ids.h"
#include "components/bookmarks/browser/bookmark_model.h"
#include "components/bookmarks/browser/bookmark_utils.h"
#include "components/performance_manager/public/graph/page_node.h"
#include "components/performance_manager/public/performance_manager.h"
#include "components/sessions/content/session_tab_helper.h"
#include "components/viz/common/frame_sinks/copy_output_result.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/webui_config_map.h"
#include "ui/gfx/codec/png_codec.h"

namespace veloq {
namespace {
using resource_coordinator::TabLifecycleUnitExternal;

bool Sleeping(content::WebContents* tab) {
  auto* unit = TabLifecycleUnitExternal::FromWebContents(tab);
  return unit && unit->GetTabState() == ::mojom::LifecycleUnitState::DISCARDED;
}

int TabIndex(TabStripModel* strip, int id) {
  for (int i = 0; i < strip->count(); ++i) {
    if (sessions::SessionTabHelper::IdForTab(strip->GetWebContentsAt(i)).id() ==
        id) {
      return i;
    }
  }
  return -1;
}



struct Capture {
  bool success = false;
  std::string path;
  std::string data_url;
};

Capture EncodeCapture(SkBitmap bitmap, base::FilePath directory, bool save, bool include_data_url) {
  auto data = gfx::PNGCodec::EncodeBGRASkBitmap(bitmap, false);
  if (!data) {
    return {};
  }
  Capture result;
  if (include_data_url) {
    result.data_url = "data:image/png;base64," + base::Base64Encode(*data);
  }
  if (save) {
    if (directory.empty() || !base::CreateDirectory(directory)) {
      return result;
    }
    auto path = directory.AppendASCII(
        "Veloq-" + base::Uuid::GenerateRandomV4().AsLowercaseString() + ".png");
    if (!base::ImportantFileWriter::WriteFileAtomically(
            path, base::as_string_view(base::span(*data)))) {
      return result;
    }
    result.path = path.AsUTF8Unsafe();
  }
  result.success = true;
  return result;
}

}  // namespace

bool VeloqFeaturesHandler::CanOpen(const GURL& url) const {
  if (!url.is_valid()) return false;
  if (url.SchemeIsHTTPOrHTTPS() || url.SchemeIsFile() || url.IsAboutBlank()) return true;
  if (url == GURL("chrome://newtab/")) return true;
  return url.SchemeIs("chrome") &&
      content::WebUIConfigMap::GetInstance().GetConfig(web_contents_->GetBrowserContext(),url);
}

BrowserWindowInterface* VeloqFeaturesHandler::BrowserWindow() const {
  auto* browser = webui::GetBrowserWindowInterface(web_contents_);
  return browser && !browser->IsDeleteScheduled() &&
                 browser->GetProfile() == web_contents_->GetBrowserContext()
             ? browser : nullptr;
}

content::WebContents* VeloqFeaturesHandler::ActivePage() const {
  auto* browser = BrowserWindow();
  return browser ? browser->GetTabStripModel()->GetActiveWebContents()
                 : nullptr;
}

void VeloqFeaturesHandler::SyncAudioTabs() {
  std::map<int32_t, content::WebContents*> tabs;
  if (auto* browser = BrowserWindow()) {
    auto* strip = browser->GetTabStripModel();
    for (int i = 0; i < strip->count(); ++i) {
      auto* tab = strip->GetWebContentsAt(i);
      tabs.emplace(sessions::SessionTabHelper::IdForTab(tab).id(), tab);
    }
  }
  audio_boost_->SyncTabs(tabs);
}

void VeloqFeaturesHandler::GetOpenTabs(GetOpenTabsCallback callback) {
  std::vector<mojom::OpenTabPtr> tabs;
  if (auto* browser = BrowserWindow()) {
    auto* strip = browser->GetTabStripModel();
    tabs.reserve(strip->count());
    for (int i = 0; i < strip->count(); ++i) {
      auto* tab = strip->GetWebContentsAt(i);
      tabs.push_back(mojom::OpenTab::New(
          sessions::SessionTabHelper::IdForTab(tab).id(),
          base::UTF16ToUTF8(tab->GetTitle()), tab->GetVisibleURL().spec(),
          strip->active_index() == i, tab->IsCurrentlyAudible(),
          strip->IsTabPinned(i), Sleeping(tab)));
    }
  }
  std::move(callback).Run(std::move(tabs));
}

void VeloqFeaturesHandler::SwitchToTab(int32_t id,
                                       SwitchToTabCallback callback) {
  auto* browser = BrowserWindow();
  int index = browser ? TabIndex(browser->GetTabStripModel(), id) : -1;
  if (index >= 0) {
    browser->GetTabStripModel()->ActivateTabAt(index);
  }
  std::move(callback).Run(index >= 0);
}

void VeloqFeaturesHandler::CloseTab(int32_t id, CloseTabCallback callback) {
  auto* browser = BrowserWindow();
  int index = browser ? TabIndex(browser->GetTabStripModel(), id) : -1;
  if (index >= 0) {
    browser->GetTabStripModel()->CloseWebContentsAt(index, 0);
  }
  std::move(callback).Run(index >= 0);
}

void VeloqFeaturesHandler::OpenUrl(const std::string& input,
                                   bool new_tab,
                                   OpenUrlCallback callback) {
  GURL url(input);
  auto* browser = BrowserWindow();
  bool ok = browser && CanOpen(url);
  if (ok) {
    browser->OpenGURL(url, new_tab ? WindowOpenDisposition::kNewForegroundTab
                                   : WindowOpenDisposition::kCurrentTab);
  }
  std::move(callback).Run(ok);
}

void VeloqFeaturesHandler::OpenWorkspace(const std::string& id,
                                         OpenWorkspaceCallback callback) {
  GetWorkspaces(base::BindOnce(
      [](base::WeakPtr<VeloqFeaturesHandler> self, std::string id,
         OpenWorkspaceCallback callback,
         std::vector<mojom::WorkspacePtr> items) {
        if (!self) {
          return;
        }
        auto* browser = self->BrowserWindow();
        bool opened = false;
        for (const auto& item : items) {
          if (!browser || item->id != id) {
            continue;
          }
          for (const auto& spec : item->urls) {
            GURL url(spec);
            if (!self->CanOpen(url)) {
              continue;
            }
            browser->OpenGURL(
                url, opened ? WindowOpenDisposition::kNewBackgroundTab
                            : WindowOpenDisposition::kNewForegroundTab);
            opened = true;
          }
        }
        std::move(callback).Run(opened);
      },
      GetWeakPtr(), id, std::move(callback)));
}

void VeloqFeaturesHandler::SearchBookmarks(const std::string& query,
                                           SearchBookmarksCallback callback) {
  std::vector<mojom::ShortcutPtr> entries;
  auto* model = BookmarkModelFactory::GetForBrowserContext(
      web_contents_->GetBrowserContext());
  if (model && model->loaded()) {
    bookmarks::QueryFields fields;
    fields.word_phrase_query =
        std::make_unique<std::u16string>(base::UTF8ToUTF16(query));
    for (auto* node :
         bookmarks::GetBookmarksMatchingProperties(model, fields, 100)) {
      if (node->is_url()) {
        entries.push_back(mojom::Shortcut::New(
            base::NumberToString(node->id()),
            base::UTF16ToUTF8(node->GetTitle()), node->url().spec()));
      }
    }
  }
  std::move(callback).Run(std::move(entries));
}

void VeloqFeaturesHandler::ExecuteBrowserAction(
    const std::string& action,
    ExecuteBrowserActionCallback callback) {
  auto* browser = BrowserWindow();
  auto* view =
      browser ? BrowserView::GetBrowserViewForBrowser(browser) : nullptr;
  if (!view) {
    std::move(callback).Run(false);
    return;
  }
  bool ok = true;
  if (action == "toggle_zen_mode") {
    view->VeloqZenModeToggled();
  } else if (action == "toggle_split_view") {
    view->VeloqSplitViewToggled(!view->IsInSplitView());
  } else if (action == "toggle_ai_dock") {
    view->VeloqAiDockToggled(true);
  } else if (action == "toggle_clipvault") {
    view->VeloqClipVaultToggled(true);
  } else if (action == "open_palette") {
    view->VeloqCommandPaletteRequested();
  } else if (action == "close_palette") {
    VeloqPaletteOverlay::CloseIfOpen(view);
  } else if (action == "toggle_pomodoro") {
    if (autopilot_controller_->IsFocusSessionActive()) {
      autopilot_controller_->StopFocusSession();
    } else {
      autopilot_controller_->StartFocusSession(25);
    }
  } else {
    int command = 0;
    if (action == "new_incognito") {
      command = IDC_NEW_INCOGNITO_WINDOW;
    } else if (action == "open_downloads") {
      command = IDC_SHOW_DOWNLOADS;
    } else if (action == "open_history") {
      command = IDC_SHOW_HISTORY;
    } else if (action == "open_settings") {
      command = IDC_OPTIONS;
    }
    ok = command && chrome::IsCommandEnabled(browser, command) &&
         chrome::ExecuteCommand(browser, command);
  }
  std::move(callback).Run(ok);
}

void VeloqFeaturesHandler::GetPerformanceStats(
    GetPerformanceStatsCallback callback) {
  int count = 0, sleeping = 0;
  if (auto* browser = BrowserWindow()) {
    auto* strip = browser->GetTabStripModel();
    count = strip->count();
    for (int i = 0; i < count; ++i) {
      sleeping += Sleeping(strip->GetWebContentsAt(i));
    }
  }
  base::ThreadPool::PostTaskAndReplyWithResult(
      FROM_HERE, {base::MayBlock(), base::TaskPriority::USER_VISIBLE},
      base::BindOnce(&VeloqAutopilotController::ReadProcessWorkingSetRamMb),
      base::BindOnce(
          [](GetPerformanceStatsCallback cb, int count, int sleeping,
             std::string mode, uint64_t mb) {
            std::move(cb).Run(mb, count, sleeping, mode);
          },
          std::move(callback), count, sleeping, autopilot_controller_->mode()));
}

void VeloqFeaturesHandler::SleepInactiveTabs(
    SleepInactiveTabsCallback callback) {
  std::move(callback).Run(SleepBackgroundTabs(BrowserWindow()));
}

int VeloqFeaturesHandler::SleepBackgroundTabs(BrowserWindowInterface* browser) {
  using namespace performance_manager;
  int count = 0;
  if (browser) {
    auto* strip = browser->GetTabStripModel();
    for (int i = 0; i < strip->count(); ++i) {
      if (i == strip->active_index() || strip->IsTabPinned(i)) {
        continue;
      }
      auto* contents = strip->GetWebContentsAt(i);
      auto page =
          PerformanceManager::GetPrimaryPageNodeForWebContents(contents);
      auto* unit = TabLifecycleUnitExternal::FromWebContents(contents);
      auto* policy = page ? policies::DiscardEligibilityPolicy::GetFromGraph(
                                page->GetGraph())
                          : nullptr;
      constexpr auto reason = ::mojom::LifecycleUnitDiscardReason::PROACTIVE;
      if (policy && unit && unit->IsAutoDiscardable() &&
          policy->CanDiscard(page.get(), reason, true) ==
              policies::CanDiscardResult::kEligible &&
          unit->DiscardTab(reason)) {
        ++count;
      }
    }
  }
  return count;
}

void VeloqFeaturesHandler::GetActivePageContext(
    GetActivePageContextCallback callback) {
  auto* page = ActivePage();
  if (!page || !page->GetLastCommittedURL().SchemeIsHTTPOrHTTPS()) {
    std::move(callback).Run(mojom::PageContext::New());
    return;
  }
  page->GetPrimaryMainFrame()->ExecuteJavaScriptInIsolatedWorld(
      u"({title: document.title, url: location.href, text: "
      u"(document.body?.innerText || '').slice(0,8000), selection: "
      u"String(getSelection()).slice(0,8000)})",
      base::BindOnce(
          [](GetActivePageContextCallback cb, base::Value result) {
            auto context = mojom::PageContext::New();
            if (auto* dict = result.GetIfDict()) {
              if (auto* value = dict->FindString("title")) {
                context->title = *value;
              }
              if (auto* value = dict->FindString("url")) {
                context->url = *value;
              }
              if (auto* value = dict->FindString("text")) {
                context->text = *value;
              }
              if (auto* value = dict->FindString("selection")) {
                context->selection = *value;
              }
            }
            std::move(cb).Run(std::move(context));
          },
          std::move(callback)),
      ISOLATED_WORLD_ID_CHROME_INTERNAL);
}

void VeloqFeaturesHandler::CaptureVisiblePage(
    bool save,
    CaptureVisiblePageCallback callback) {
  CapturePage(ActivePage(), save, /*include_data_url=*/true,
              std::move(callback));
}

void VeloqFeaturesHandler::CapturePage(content::WebContents* page,
                                       bool save,
                                       bool include_data_url,
                                       CaptureVisiblePageCallback callback) {
  auto* view = page ? page->GetRenderWidgetHostView() : nullptr;
  if (!view) {
    std::move(callback).Run(false, "", "");
    return;
  }
  auto directory = DownloadPrefs::FromBrowserContext(page->GetBrowserContext())
                       ->DownloadPath();
  view->CopyFromSurface(
      gfx::Rect(), gfx::Size(), base::Seconds(5),
      base::BindOnce(
          [](base::FilePath directory, bool save, bool include_data_url,
             CaptureVisiblePageCallback callback,
             const content::CopyFromSurfaceResult& result) {
            if (!result.has_value() || result->bitmap.drawsNothing()) {
              std::move(callback).Run(false, "", "");
              return;
            }
            base::ThreadPool::PostTaskAndReplyWithResult(
                FROM_HERE, {base::MayBlock(), base::TaskPriority::USER_VISIBLE},
                base::BindOnce(&EncodeCapture, result->bitmap, directory, save,
                               include_data_url),
                base::BindOnce(
                    [](CaptureVisiblePageCallback cb, Capture capture) {
                      std::move(cb).Run(capture.success, capture.path,
                                        capture.data_url);
                    },
                    std::move(callback)));
          },
          directory, save, include_data_url, std::move(callback)));
}
}  // namespace veloq
