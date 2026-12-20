// Copyright 2026 The Veloq Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_VELOQ_FEATURES_VELOQ_FEATURES_HANDLER_H_
#define CHROME_BROWSER_VELOQ_FEATURES_VELOQ_FEATURES_HANDLER_H_

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "base/memory/raw_ptr.h"
#include "base/memory/ref_counted.h"
#include "base/values.h"
#include "base/memory/weak_ptr.h"
#include "chrome/browser/veloq/features/veloq_ai_bridge.h"
#include "chrome/browser/veloq/features/veloq_audio_boost.h"
#include "chrome/browser/veloq/features/veloq_autopilot_controller.h"
#include "chrome/browser/veloq/features/veloq_clipboard_service.h"
#include "chrome/browser/veloq/features/veloq_features.mojom.h"
#include "chrome/browser/veloq/features/veloq_ocr_win.h"
#include "content/public/browser/render_widget_host_view.h"
#include "mojo/public/cpp/bindings/receiver.h"
#include "mojo/public/cpp/bindings/remote.h"

class BrowserWindowInterface;

namespace content {
class WebContents;
}  // namespace content

namespace network {
class SharedURLLoaderFactory;
}  // namespace network

namespace veloq {

using StateCache = base::RefCountedData<std::optional<base::DictValue>>;

// Bridges Mojo IPC requests from Veloq WebUI frontend to native C++ backend
// services.
class VeloqFeaturesHandler : public mojom::VeloqFeaturesHandler,
                             public VeloqClipboardService::Observer,
                             public VeloqAutopilotController::Observer,
                             public VeloqAudioBoost::Observer {
 public:
  VeloqFeaturesHandler(
      mojo::PendingReceiver<mojom::VeloqFeaturesHandler> receiver,
      content::WebContents* web_contents,
      scoped_refptr<network::SharedURLLoaderFactory> url_loader_factory,
      const base::FilePath& profile_path);

  ~VeloqFeaturesHandler() override;

  VeloqFeaturesHandler(const VeloqFeaturesHandler&) = delete;
  VeloqFeaturesHandler& operator=(const VeloqFeaturesHandler&) = delete;

  // Browser Data Provider Delegate (implemented by VeloqBrowserDataProvider)
  class BrowserDataProvider {
   public:
    virtual ~BrowserDataProvider() = default;
    virtual void GetDownloads(GetDownloadsCallback callback) = 0;
    virtual void OpenDownload(const std::string& id,
                              OpenDownloadCallback callback) = 0;
    virtual void ShowInFolder(const std::string& id,
                              ShowInFolderCallback callback) = 0;
    virtual void CancelDownload(const std::string& id,
                                CancelDownloadCallback callback) = 0;
    virtual void PauseDownload(const std::string& id,
                               PauseDownloadCallback callback) = 0;
    virtual void ResumeDownload(const std::string& id,
                                ResumeDownloadCallback callback) = 0;
    virtual void ClearFinishedDownloads(
        ClearFinishedDownloadsCallback callback) = 0;
    virtual void GetHistory(const std::string& query,
                            int32_t max_count,
                            GetHistoryCallback callback) = 0;
    virtual void DeleteHistoryUrl(const std::string& url,
                                  DeleteHistoryUrlCallback callback) = 0;
    virtual void ClearRecentHistory(ClearRecentHistoryCallback callback) = 0;
    virtual void SetShieldPolling(bool enabled) = 0;
    virtual void GetShieldStats(GetShieldStatsCallback callback) = 0;
    virtual void SetShieldLevel(int32_t level,
                                SetShieldLevelCallback callback) = 0;
    virtual void SetSafePayMode(bool enable,
                                SetSafePayModeCallback callback) = 0;
    virtual void WhitelistDomain(const std::string& domain,
                                 WhitelistDomainCallback callback) = 0;
  };

  void SetBrowserDataProvider(std::unique_ptr<BrowserDataProvider> provider);
  BrowserDataProvider* browser_data_provider() const {
    return browser_data_provider_.get();
  }
  base::WeakPtr<VeloqFeaturesHandler> GetWeakPtr() {
    return weak_factory_.GetWeakPtr();
  }

  static int SleepBackgroundTabs(BrowserWindowInterface* browser);
  static void CapturePage(content::WebContents* page,
                          bool save,
                          bool include_data_url,
                          CaptureVisiblePageCallback callback);

  // mojom::VeloqFeaturesHandler:
  void SetObserver(
      mojo::PendingRemote<mojom::VeloqFeaturesObserver> observer) override;

  void GetDiscoverFeed(const std::string& category,
                       GetDiscoverFeedCallback callback) override;
  void RefreshDiscoverFeed(const std::string& category,
                           RefreshDiscoverFeedCallback callback) override;
  void GetWeather(GetWeatherCallback callback) override;
  void EditShortcut(const std::string& id,
                    const std::string& title,
                    const std::string& url,
                    EditShortcutCallback callback) override;
  void GetShortcuts(GetShortcutsCallback callback) override;
  void AddShortcut(const std::string& title,
                   const std::string& url,
                   AddShortcutCallback callback) override;
  void RemoveShortcut(const std::string& id,
                      RemoveShortcutCallback callback) override;
  void ReorderShortcuts(const std::vector<std::string>& ids,
                        ReorderShortcutsCallback callback) override;
  void SaveScratchpad(const std::string& content,
                      SaveScratchpadCallback callback) override;
  void GetVeloqPrefs(GetVeloqPrefsCallback callback) override;
  void SetVeloqPrefs(const base::flat_map<std::string, std::string>& prefs,
                     SetVeloqPrefsCallback callback) override;
  void GetWorkspaces(GetWorkspacesCallback callback) override;
  void SaveCurrentAsWorkspace(const std::string& name,
                              const std::string& color,
                              SaveCurrentAsWorkspaceCallback callback) override;
  void OpenWorkspace(const std::string& id,
                     OpenWorkspaceCallback callback) override;
  void DeleteWorkspace(const std::string& id,
                       DeleteWorkspaceCallback callback) override;
  void GetOpenTabs(GetOpenTabsCallback callback) override;
  void SwitchToTab(int32_t tab_id, SwitchToTabCallback callback) override;
  void CloseTab(int32_t tab_id, CloseTabCallback callback) override;
  void OpenUrl(const std::string& url,
               bool new_tab,
               OpenUrlCallback callback) override;
  void SearchBookmarks(const std::string& query,
                       SearchBookmarksCallback callback) override;
  void SearchWeb(const std::string& query,
                 SearchWebCallback callback) override;
  void ExecuteBrowserAction(const std::string& action,
                            ExecuteBrowserActionCallback callback) override;
  void GetActivePageContext(GetActivePageContextCallback callback) override;
  void QueryAi(const std::string& provider,
               const std::string& prompt,
               QueryAiCallback callback) override;
  void GetPerformanceStats(GetPerformanceStatsCallback callback) override;
  void SleepInactiveTabs(SleepInactiveTabsCallback callback) override;
  void CaptureVisiblePage(bool save_to_downloads,
                          CaptureVisiblePageCallback callback) override;

  // Real Downloads
  void GetDownloads(GetDownloadsCallback callback) override;
  void OpenDownload(const std::string& id,
                    OpenDownloadCallback callback) override;
  void ShowInFolder(const std::string& id,
                    ShowInFolderCallback callback) override;
  void CancelDownload(const std::string& id,
                      CancelDownloadCallback callback) override;
  void PauseDownload(const std::string& id,
                     PauseDownloadCallback callback) override;
  void ResumeDownload(const std::string& id,
                      ResumeDownloadCallback callback) override;
  void ClearFinishedDownloads(ClearFinishedDownloadsCallback callback) override;

  // Real History
  void GetHistory(const std::string& query,
                  int32_t max_count,
                  GetHistoryCallback callback) override;
  void DeleteHistoryUrl(const std::string& url,
                        DeleteHistoryUrlCallback callback) override;
  void ClearRecentHistory(ClearRecentHistoryCallback callback) override;

  // Real Veloq Shield Stats
  void GetShieldStats(GetShieldStatsCallback callback) override;
  void SetShieldLevel(int32_t level, SetShieldLevelCallback callback) override;
  void SetSafePayMode(bool enable, SetSafePayModeCallback callback) override;
  void WhitelistDomain(const std::string& domain,
                       WhitelistDomainCallback callback) override;

  void GetWhitelistedDomains(GetWhitelistedDomainsCallback callback) override;
  void RemoveWhitelistedDomain(
      const std::string& domain,
      RemoveWhitelistedDomainCallback callback) override;

  // ClipVault CRUD & Queue
  void GetClips(GetClipsCallback callback) override;
  void DeleteClip(const std::string& id, DeleteClipCallback callback) override;
  void ClearClips(ClearClipsCallback callback) override;
  void TogglePinClip(const std::string& id,
                     TogglePinClipCallback callback) override;
  void ToggleQueueClip(const std::string& id,
                       ToggleQueueClipCallback callback) override;
  void PasteMergedQueue(PasteMergedQueueCallback callback) override;
  void ClearQueue(ClearQueueCallback callback) override;
  void SanitizeAndCopyUrl(const std::string& raw_url,
                          SanitizeAndCopyUrlCallback callback) override;

  // Scratchpad & Snippets
  void GetScratchpad(GetScratchpadCallback callback) override;
  void SetScratchpad(const std::string& content,
                     SetScratchpadCallback callback) override;
  void GetSnippets(GetSnippetsCallback callback) override;
  void SaveSnippet(const std::string& trigger,
                   const std::string& replacement,
                   SaveSnippetCallback callback) override;
  void DeleteSnippet(const std::string& trigger,
                     DeleteSnippetCallback callback) override;

  // WinRT OCR
  void TriggerRegionOcr(int32_t x,
                        int32_t y,
                        int32_t width,
                        int32_t height,
                        TriggerRegionOcrCallback callback) override;

  // Multi-AI Bridge
  void GetPageDigest(const std::string& task_type,
                     GetPageDigestCallback callback) override;
  void QueryLocalOllama(const std::string& model,
                        const std::string& prompt,
                        QueryLocalOllamaCallback callback) override;
  void GetAiHandoffUrl(const std::string& provider,
                       const std::string& prompt,
                       GetAiHandoffUrlCallback callback) override;

  // Autopilot Engine
  void SetAutopilotMode(const std::string& mode,
                        SetAutopilotModeCallback callback) override;
  void GetAutopilotState(GetAutopilotStateCallback callback) override;
  void SetFocusBlocklist(const std::vector<std::string>& domains,
                         SetFocusBlocklistCallback callback) override;
  void GetFocusBlocklist(GetFocusBlocklistCallback callback) override;
  void StartFocusSession(int32_t duration_minutes,
                         StartFocusSessionCallback callback) override;
  void StopFocusSession(StopFocusSessionCallback callback) override;

  // Audio Booster
  void GetTabAudioList(GetTabAudioListCallback callback) override;
  void SetTabAudioGain(int32_t tab_id,
                       int32_t gain_percent,
                       SetTabAudioGainCallback callback) override;
  void SetTabAudioMute(int32_t tab_id,
                       bool mute,
                       SetTabAudioMuteCallback callback) override;

  // System Metrics
  void GetLiveSystemMetrics(GetLiveSystemMetricsCallback callback) override;

  // Observers:
  void OnClipboardVaultUpdated() override;
  void OnAutopilotStateChanged(const mojom::AutopilotState& state) override;
  void OnTabAudioListChanged() override;
  void OnDownloadsUpdated(
      const std::vector<mojom::DownloadEntryPtr>& downloads);
  void OnShieldStatsUpdated(const mojom::ShieldStats& stats);

 private:
  bool CanOpen(const GURL& url) const;
  void SyncAudioTabs();
  void ScheduleObserverUpdate();
  void FlushObserverUpdates();
  BrowserWindowInterface* BrowserWindow() const;
  content::WebContents* ActivePage() const;
  void ReadState(base::OnceCallback<void(base::DictValue)> callback);
  void UpdateState(base::OnceCallback<bool(base::DictValue&)> change,
                   base::OnceCallback<void(bool)> callback);
  void OnSurfaceCopyCompleted(TriggerRegionOcrCallback callback,
                              const content::CopyFromSurfaceResult& result);

  mojo::Receiver<mojom::VeloqFeaturesHandler> receiver_;
  mojo::Remote<mojom::VeloqFeaturesObserver> observer_;

  scoped_refptr<StateCache> state_cache_;
  base::OneShotTimer observer_timer_;
  bool clips_dirty_ = false;
  bool audio_dirty_ = false;
  std::optional<std::vector<mojom::ClipItemPtr>> last_clips_;
  std::optional<std::vector<mojom::TabAudioInfoPtr>> last_audio_;
  base::FilePath profile_path_;
  raw_ptr<content::WebContents> web_contents_;
  scoped_refptr<network::SharedURLLoaderFactory> url_loader_factory_;

  std::unique_ptr<BrowserDataProvider> browser_data_provider_;
  raw_ptr<VeloqClipboardService> clipboard_service_;
  std::unique_ptr<VeloqOcrWin> ocr_win_;
  std::unique_ptr<VeloqAiBridge> ai_bridge_;
  raw_ptr<VeloqAutopilotController> autopilot_controller_;
  std::unique_ptr<VeloqAudioBoost> audio_boost_;

  base::WeakPtrFactory<VeloqFeaturesHandler> weak_factory_{this};
};

}  // namespace veloq

#endif  // CHROME_BROWSER_VELOQ_FEATURES_VELOQ_FEATURES_HANDLER_H_
