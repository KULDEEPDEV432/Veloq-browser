// Copyright 2026 The Veloq Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/veloq/webui_host/veloq_browser_data_provider.h"

#include <optional>
#include <utility>

#include "base/strings/string_number_conversions.h"
#include "base/strings/utf_string_conversions.h"
#include "base/time/time.h"
#include "base/task/thread_pool.h"
#include "components/history/core/browser/history_service.h"
#include "url/gurl.h"

namespace veloq {

VeloqBrowserDataProvider::VeloqBrowserDataProvider(
    content::DownloadManager* download_manager,
    history::HistoryService* history_service)
    : download_manager_(download_manager), history_service_(history_service ? history_service->AsWeakPtr() : nullptr) {
  if (download_manager_) {
    download_manager_->AddObserver(this);

    content::DownloadManager::DownloadVector downloads;
    download_manager_->GetAllDownloads(&downloads);
    for (download::DownloadItem* item : downloads) {
      if (item) {
        item->AddObserver(this);
        observed_items_.insert(item);
      }
    }
  }

}

void VeloqBrowserDataProvider::SetShieldPolling(bool enabled) {
  if (!enabled) {
    stats_poll_timer_.Stop();
    last_stats_.reset();
    return;
  }
  if (stats_poll_timer_.IsRunning()) {
    return;
  }
  stats_poll_timer_.Start(
      FROM_HERE, base::Seconds(3),
      base::BindRepeating(&VeloqBrowserDataProvider::PollShieldStats,
                          weak_factory_.GetWeakPtr()));
}

VeloqBrowserDataProvider::~VeloqBrowserDataProvider() {
  if (download_manager_) {
    download_manager_->RemoveObserver(this);
    download_manager_ = nullptr;
  }
  for (download::DownloadItem* item : observed_items_) {
    if (item) {
      item->RemoveObserver(this);
    }
  }
  observed_items_.clear();
  stats_poll_timer_.Stop();
}

void VeloqBrowserDataProvider::SetDownloadsUpdatedCallback(
    DownloadsUpdatedCallback cb) {
  downloads_updated_cb_ = std::move(cb);
}

void VeloqBrowserDataProvider::SetShieldStatsUpdatedCallback(
    ShieldStatsUpdatedCallback cb) {
  shield_stats_updated_cb_ = std::move(cb);
}

// --- Downloads ---
void VeloqBrowserDataProvider::GetDownloads(
    mojom::VeloqFeaturesHandler::GetDownloadsCallback callback) {
  std::move(callback).Run(BuildDownloadEntries());
}

void VeloqBrowserDataProvider::OpenDownload(
    const std::string& id,
    mojom::VeloqFeaturesHandler::OpenDownloadCallback callback) {
  download::DownloadItem* item = FindDownloadItem(id);
  if (item && item->CanOpenDownload()) {
    item->OpenDownload();
    std::move(callback).Run(true);
  } else {
    std::move(callback).Run(false);
  }
}

void VeloqBrowserDataProvider::ShowInFolder(
    const std::string& id,
    mojom::VeloqFeaturesHandler::ShowInFolderCallback callback) {
  download::DownloadItem* item = FindDownloadItem(id);
  if (item) {
    item->ShowDownloadInShell();
    std::move(callback).Run(true);
  } else {
    std::move(callback).Run(false);
  }
}

void VeloqBrowserDataProvider::CancelDownload(
    const std::string& id,
    mojom::VeloqFeaturesHandler::CancelDownloadCallback callback) {
  download::DownloadItem* item = FindDownloadItem(id);
  if (item) {
    item->Cancel(/*user_cancel=*/true);
    std::move(callback).Run(true);
  } else {
    std::move(callback).Run(false);
  }
}

void VeloqBrowserDataProvider::PauseDownload(
    const std::string& id,
    mojom::VeloqFeaturesHandler::PauseDownloadCallback callback) {
  download::DownloadItem* item = FindDownloadItem(id);
  if (item) {
    item->Pause();
    std::move(callback).Run(true);
  } else {
    std::move(callback).Run(false);
  }
}

void VeloqBrowserDataProvider::ResumeDownload(
    const std::string& id,
    mojom::VeloqFeaturesHandler::ResumeDownloadCallback callback) {
  download::DownloadItem* item = FindDownloadItem(id);
  if (item && item->CanResume()) {
    item->Resume(/*user_resume=*/true);
    std::move(callback).Run(true);
  } else {
    std::move(callback).Run(false);
  }
}

void VeloqBrowserDataProvider::ClearFinishedDownloads(
    mojom::VeloqFeaturesHandler::ClearFinishedDownloadsCallback callback) {
  if (download_manager_) {
    content::DownloadManager::DownloadVector items;
    download_manager_->GetAllDownloads(&items);
    for (download::DownloadItem* item : items) {
      if (item && item->IsDone()) {
        item->Remove();
      }
    }
  }
  std::move(callback).Run(true);
}

// --- History ---
void VeloqBrowserDataProvider::GetHistory(
    const std::string& query,
    int32_t max_count,
    mojom::VeloqFeaturesHandler::GetHistoryCallback callback) {
  if (!history_service_) {
    std::move(callback).Run(std::vector<mojom::HistoryEntryPtr>());
    return;
  }

  history::QueryOptions options;
  options.max_count = max_count > 0 ? max_count : 200;
  options.duplicate_policy = history::QueryOptions::REMOVE_ALL_DUPLICATES;

  history_service_->QueryHistory(
      base::UTF8ToUTF16(query), options,
      base::BindOnce(&VeloqBrowserDataProvider::OnHistoryQueryComplete,
                     weak_factory_.GetWeakPtr(), std::move(callback)),
      &history_tracker_);
}

void VeloqBrowserDataProvider::OnHistoryQueryComplete(
    mojom::VeloqFeaturesHandler::GetHistoryCallback callback,
    history::QueryResults results) {
  std::vector<mojom::HistoryEntryPtr> entries;
  entries.reserve(results.size());

  for (const auto& row : results) {
    auto entry = mojom::HistoryEntry::New();
    entry->id = base::NumberToString(row.id());
    entry->url = row.url().spec();
    entry->title = base::UTF16ToUTF8(row.title());
    entry->last_visit_time_ms =
        row.last_visit().InMillisecondsSinceUnixEpoch();
    entry->visit_count = row.visit_count();
    entries.push_back(std::move(entry));
  }

  std::move(callback).Run(std::move(entries));
}

void VeloqBrowserDataProvider::DeleteHistoryUrl(
    const std::string& url,
    mojom::VeloqFeaturesHandler::DeleteHistoryUrlCallback callback) {
  if (history_service_ && !url.empty()) {
    history_service_->DeleteURLs({GURL(url)});
    std::move(callback).Run(true);
  } else {
    std::move(callback).Run(false);
  }
}

void VeloqBrowserDataProvider::ClearRecentHistory(
    mojom::VeloqFeaturesHandler::ClearRecentHistoryCallback callback) {
  if (history_service_) {
    history_service_->ExpireHistoryBetween(
        /*restrict_urls=*/{}, /*restrict_app_id=*/std::nullopt, base::Time(),
        base::Time::Max(),
        /*user_initiated=*/true,
        base::BindOnce(
            [](mojom::VeloqFeaturesHandler::ClearRecentHistoryCallback cb) {
              std::move(cb).Run(true);
            },
            std::move(callback)),
        &history_tracker_);
  } else {
    std::move(callback).Run(false);
  }
}

// --- Shield Stats & Controls ---
void VeloqBrowserDataProvider::GetShieldStats(
    mojom::VeloqFeaturesHandler::GetShieldStatsCallback callback) {
  base::ThreadPool::PostTaskAndReplyWithResult(
      FROM_HERE, {base::MayBlock(), base::TaskPriority::USER_VISIBLE},
      base::BindOnce(&VeloqBrowserDataProvider::BuildShieldStats),
      std::move(callback));
}

void VeloqBrowserDataProvider::SetShieldLevel(
    int32_t level,
    mojom::VeloqFeaturesHandler::SetShieldLevelCallback callback) {
  bool ok = veloq::SetShieldLevel(level);
  std::move(callback).Run(ok);
}

void VeloqBrowserDataProvider::SetSafePayMode(
    bool enable,
    mojom::VeloqFeaturesHandler::SetSafePayModeCallback callback) {
  bool ok = veloq::SetSafePayMode(enable);
  std::move(callback).Run(ok);
}

void VeloqBrowserDataProvider::WhitelistDomain(
    const std::string& domain,
    mojom::VeloqFeaturesHandler::WhitelistDomainCallback callback) {
  bool ok = veloq::WhitelistDomain(domain);
  std::move(callback).Run(ok);
}

// --- content::DownloadManager::Observer ---
void VeloqBrowserDataProvider::OnDownloadCreated(
    content::DownloadManager* manager,
    download::DownloadItem* item) {
  if (item && observed_items_.find(item) == observed_items_.end()) {
    item->AddObserver(this);
    observed_items_.insert(item);
  }
  NotifyDownloadsUpdated();
}

void VeloqBrowserDataProvider::ManagerGoingDown(
    content::DownloadManager* manager) {
  download_manager_ = nullptr;
  for (download::DownloadItem* item : observed_items_) {
    if (item) {
      item->RemoveObserver(this);
    }
  }
  observed_items_.clear();
}

// --- download::DownloadItem::Observer ---
void VeloqBrowserDataProvider::OnDownloadUpdated(
    download::DownloadItem* item) {
  NotifyDownloadsUpdated();
}

void VeloqBrowserDataProvider::OnDownloadOpened(
    download::DownloadItem* item) {
  NotifyDownloadsUpdated();
}

void VeloqBrowserDataProvider::OnDownloadRemoved(
    download::DownloadItem* item) {
  if (observed_items_.erase(item)) item->RemoveObserver(this);
  NotifyDownloadsUpdated();
}

void VeloqBrowserDataProvider::OnDownloadDestroyed(
    download::DownloadItem* item) {
  observed_items_.erase(item);
}

// --- Helpers ---
download::DownloadItem* VeloqBrowserDataProvider::FindDownloadItem(
    const std::string& id) {
  if (!download_manager_) {
    return nullptr;
  }

  download::DownloadItem* item = download_manager_->GetDownloadByGuid(id);
  if (item) {
    return item;
  }

  uint32_t num_id = 0;
  if (base::StringToUint(id, &num_id)) {
    item = download_manager_->GetDownload(num_id);
    if (item) {
      return item;
    }
  }

  content::DownloadManager::DownloadVector items;
  download_manager_->GetAllDownloads(&items);
  for (download::DownloadItem* it : items) {
    if (it && (it->GetGuid() == id ||
               base::NumberToString(it->GetId()) == id)) {
      return it;
    }
  }
  return nullptr;
}

std::vector<mojom::DownloadEntryPtr>
VeloqBrowserDataProvider::BuildDownloadEntries() {
  std::vector<mojom::DownloadEntryPtr> entries;
  if (!download_manager_) {
    return entries;
  }

  content::DownloadManager::DownloadVector items;
  download_manager_->GetAllDownloads(&items);
  entries.reserve(items.size());

  for (download::DownloadItem* item : items) {
    if (!item) {
      continue;
    }

    auto entry = mojom::DownloadEntry::New();
    entry->id = item->GetGuid().empty()
                    ? base::NumberToString(item->GetId())
                    : item->GetGuid();

    entry->file_name = base::UTF16ToUTF8(
        item->GetFileNameToReportUser().LossyDisplayName());
    if (entry->file_name.empty()) {
      entry->file_name =
          item->GetTargetFilePath().BaseName().AsUTF8Unsafe();
    }
    if (entry->file_name.empty()) {
      entry->file_name = "download";
    }

    entry->url = item->GetURL().spec();
    entry->mime_type = item->GetMimeType();
    entry->total_bytes = item->GetTotalBytes();
    entry->received_bytes = item->GetReceivedBytes();

    switch (item->GetState()) {
      case download::DownloadItem::IN_PROGRESS:
        entry->state = item->IsPaused() ? "paused" : "in_progress";
        break;
      case download::DownloadItem::COMPLETE:
        entry->state = "complete";
        break;
      case download::DownloadItem::CANCELLED:
        entry->state = "cancelled";
        break;
      case download::DownloadItem::INTERRUPTED:
        entry->state = "interrupted";
        break;
      default:
        entry->state = "in_progress";
        break;
    }

    entry->target_path = item->GetTargetFilePath().AsUTF8Unsafe();
    entries.push_back(std::move(entry));
  }
  return entries;
}

void VeloqBrowserDataProvider::NotifyDownloadsUpdated() {
  if (downloads_updated_cb_) {
    downloads_updated_cb_.Run(BuildDownloadEntries());
  }
}

mojom::ShieldStatsPtr VeloqBrowserDataProvider::BuildShieldStats() {
  ShieldStatsSnapshot snap = veloq::GetLiveShieldStats();
  auto stats = mojom::ShieldStats::New();
  stats->ads_blocked = snap.ads_blocked;
  stats->trackers_blocked = snap.trackers_blocked;
  stats->bytes_saved = snap.bytes_saved;
  stats->ms_saved = snap.ms_saved;
  stats->fp_normalized = snap.fp_normalized;
  stats->clipboard_blocked = snap.clipboard_blocked;
  stats->safepay_passed = snap.safepay_passed;
  stats->shield_level = veloq::GetShieldLevel();
  stats->safepay_enabled = veloq::IsSafePayEnabled();
  stats->data_saved_kb = snap.bytes_saved / 1024;
  stats->time_saved_ms = snap.ms_saved;
  stats->mode = stats->safepay_enabled ? "SafePay" : "Auto";
  return stats;
}

void VeloqBrowserDataProvider::PollShieldStats() {
  if (poll_pending_) {
    return;
  }
  poll_pending_ = true;
  GetShieldStats(base::BindOnce(
      [](base::WeakPtr<VeloqBrowserDataProvider> self,
         mojom::ShieldStatsPtr stats) {
        if (!self) {
          return;
        }
        self->poll_pending_ = false;
        if (!self->stats_poll_timer_.IsRunning() ||
            (self->last_stats_ && stats->Equals(*self->last_stats_))) {
          return;
        }
        self->last_stats_ = std::move(stats);
        if (self->shield_stats_updated_cb_) {
          self->shield_stats_updated_cb_.Run(*self->last_stats_);
        }
      },
      weak_factory_.GetWeakPtr()));
}

}  // namespace veloq
