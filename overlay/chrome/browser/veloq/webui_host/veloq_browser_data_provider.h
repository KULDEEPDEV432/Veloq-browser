// Copyright 2026 The Veloq Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_VELOQ_WEBUI_HOST_VELOQ_BROWSER_DATA_PROVIDER_H_
#define CHROME_BROWSER_VELOQ_WEBUI_HOST_VELOQ_BROWSER_DATA_PROVIDER_H_

#include <memory>
#include <set>
#include <string>
#include <vector>

#include "base/functional/callback.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/task/cancelable_task_tracker.h"
#include "base/timer/timer.h"
#include "chrome/browser/veloq/features/veloq_features.mojom.h"
#include "chrome/browser/veloq/features/veloq_features_handler.h"
#include "chrome/browser/veloq/veloq_shield_bridge.h"
#include "components/download/public/common/download_item.h"
#include "components/history/core/browser/history_types.h"
#include "content/public/browser/download_manager.h"

namespace history {
class HistoryService;
}  // namespace history

namespace veloq {

// Integrates genuine Chromium browser services (DownloadManager, HistoryService,
// and Veloq Shield Bridge) with the Mojo VeloqFeaturesHandler backend.
class VeloqBrowserDataProvider : public VeloqFeaturesHandler::BrowserDataProvider,
                                 public content::DownloadManager::Observer,
                                 public download::DownloadItem::Observer {
 public:
  using DownloadsUpdatedCallback =
      base::RepeatingCallback<void(const std::vector<mojom::DownloadEntryPtr>&)>;
  using ShieldStatsUpdatedCallback =
      base::RepeatingCallback<void(const mojom::ShieldStats&)>;

  VeloqBrowserDataProvider(content::DownloadManager* download_manager,
                           history::HistoryService* history_service);
  ~VeloqBrowserDataProvider() override;

  VeloqBrowserDataProvider(const VeloqBrowserDataProvider&) = delete;
  VeloqBrowserDataProvider& operator=(const VeloqBrowserDataProvider&) = delete;

  void SetDownloadsUpdatedCallback(DownloadsUpdatedCallback cb);
  void SetShieldStatsUpdatedCallback(ShieldStatsUpdatedCallback cb);

  // VeloqFeaturesHandler::BrowserDataProvider:
  // --- Downloads ---
  void GetDownloads(
      mojom::VeloqFeaturesHandler::GetDownloadsCallback callback) override;
  void OpenDownload(
      const std::string& id,
      mojom::VeloqFeaturesHandler::OpenDownloadCallback callback) override;
  void ShowInFolder(
      const std::string& id,
      mojom::VeloqFeaturesHandler::ShowInFolderCallback callback) override;
  void CancelDownload(
      const std::string& id,
      mojom::VeloqFeaturesHandler::CancelDownloadCallback callback) override;
  void PauseDownload(
      const std::string& id,
      mojom::VeloqFeaturesHandler::PauseDownloadCallback callback) override;
  void ResumeDownload(
      const std::string& id,
      mojom::VeloqFeaturesHandler::ResumeDownloadCallback callback) override;
  void ClearFinishedDownloads(
      mojom::VeloqFeaturesHandler::ClearFinishedDownloadsCallback callback) override;

  // --- History ---
  void GetHistory(
      const std::string& query,
      int32_t max_count,
      mojom::VeloqFeaturesHandler::GetHistoryCallback callback) override;
  void DeleteHistoryUrl(
      const std::string& url,
      mojom::VeloqFeaturesHandler::DeleteHistoryUrlCallback callback) override;
  void ClearRecentHistory(
      mojom::VeloqFeaturesHandler::ClearRecentHistoryCallback callback) override;

  // --- Shield ---
  void GetShieldStats(
      mojom::VeloqFeaturesHandler::GetShieldStatsCallback callback) override;
  void SetShieldLevel(
      int32_t level,
      mojom::VeloqFeaturesHandler::SetShieldLevelCallback callback) override;
  void SetSafePayMode(
      bool enable,
      mojom::VeloqFeaturesHandler::SetSafePayModeCallback callback) override;
  void WhitelistDomain(
      const std::string& domain,
      mojom::VeloqFeaturesHandler::WhitelistDomainCallback callback) override;

  // content::DownloadManager::Observer:
  void OnDownloadCreated(content::DownloadManager* manager,
                         download::DownloadItem* item) override;
  void ManagerGoingDown(content::DownloadManager* manager) override;

  // download::DownloadItem::Observer:
  void OnDownloadUpdated(download::DownloadItem* item) override;
  void OnDownloadOpened(download::DownloadItem* item) override;
  void OnDownloadRemoved(download::DownloadItem* item) override;
  void OnDownloadDestroyed(download::DownloadItem* item) override;

 private:
  download::DownloadItem* FindDownloadItem(const std::string& id);
  std::vector<mojom::DownloadEntryPtr> BuildDownloadEntries();
  void NotifyDownloadsUpdated();

  void OnHistoryQueryComplete(
      mojom::VeloqFeaturesHandler::GetHistoryCallback callback,
      history::QueryResults results);

  void SetShieldPolling(bool enabled) override;
  void PollShieldStats();
  static mojom::ShieldStatsPtr BuildShieldStats();
  bool poll_pending_ = false;

  raw_ptr<content::DownloadManager> download_manager_ = nullptr;
  base::WeakPtr<history::HistoryService> history_service_;

  std::set<raw_ptr<download::DownloadItem>> observed_items_;
  base::CancelableTaskTracker history_tracker_;

  DownloadsUpdatedCallback downloads_updated_cb_;
  ShieldStatsUpdatedCallback shield_stats_updated_cb_;

  base::RepeatingTimer stats_poll_timer_;
  mojom::ShieldStatsPtr last_stats_;

  base::WeakPtrFactory<VeloqBrowserDataProvider> weak_factory_{this};
};

}  // namespace veloq

#endif  // CHROME_BROWSER_VELOQ_WEBUI_HOST_VELOQ_BROWSER_DATA_PROVIDER_H_
