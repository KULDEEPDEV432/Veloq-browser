// Copyright 2026 The Veloq Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_VELOQ_FEATURES_VELOQ_CLIPBOARD_SERVICE_H_
#define CHROME_BROWSER_VELOQ_FEATURES_VELOQ_CLIPBOARD_SERVICE_H_

#include <deque>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "base/files/file_path.h"
#include "base/functional/callback.h"
#include "base/memory/weak_ptr.h"
#include "base/observer_list.h"
#include "base/timer/timer.h"
#include "chrome/browser/veloq/features/veloq_features.mojom.h"
#include "ui/base/clipboard/clipboard_observer.h"
#include "url/gurl.h"

namespace veloq {

class VeloqClipboardService : public ui::ClipboardObserver {
 public:
  class Observer : public base::CheckedObserver {
   public:
    virtual void OnClipboardVaultUpdated() = 0;
  };

  VeloqClipboardService();
  ~VeloqClipboardService() override;

  VeloqClipboardService(const VeloqClipboardService&) = delete;
  VeloqClipboardService& operator=(const VeloqClipboardService&) = delete;

  // Initializes the service with the user profile path for JSON persistence.
  void Init(const base::FilePath& profile_path);

  void AddObserver(Observer* observer);
  void RemoveObserver(Observer* observer);

  // ui::ClipboardObserver implementation:
  void OnClipboardDataChanged() override;

  // ClipVault CRUD & Queue operations
  std::vector<mojom::ClipItemPtr> GetClips();
  bool DeleteClip(const std::string& id);
  bool ClearClips();
  bool TogglePinClip(const std::string& id);
  bool ToggleQueueClip(const std::string& id);
  std::string PasteMergedQueue();
  bool ClearQueue();

  // Clean-Link sanitization: strips marketing/tracking params (utm_*, fbclid, etc.)
  static GURL SanitizeUrl(const GURL& raw_url);
  std::string SanitizeAndCopyUrl(const std::string& raw_url_str);

  // Scratchpad
  std::string GetScratchpad() const;
  bool SetScratchpad(const std::string& content);

  // Slash Snippets (/email, /addr, /shrug, etc.)
  std::map<std::string, std::string> GetSnippets() const;
  bool SaveSnippet(const std::string& trigger, const std::string& replacement);
  bool DeleteSnippet(const std::string& trigger);

  // Write clean plain text to OS clipboard without re-capturing
  void WriteTextToClipboard(const std::string& text);

 private:
  struct InternalClip {
    std::string id;
    std::string text;
    std::string category;  // "link", "code", "otp", "text"
    int64_t timestamp_ms = 0;
    int32_t expires_in_sec = -1;
    bool pinned = false;
    bool in_queue = false;

    mojom::ClipItemPtr ToMojo() const;
  };

  void ProcessIncomingText(const std::string& text);
  void OnReadTextComplete(std::u16string raw_text16);
  std::string ClassifyText(const std::string& text, int32_t* out_expires_in_sec);
  void CheckExpiredClips();
  void ScheduleSave();
  void SaveToDisk();
  void LoadFromDisk();
  void OnLoadedFromDisk(const std::string& json_data);
  void NotifyObservers();

  base::FilePath profile_path_;
  base::FilePath vault_file_path_;
  std::deque<InternalClip> clips_;
  std::string scratchpad_;
  std::map<std::string, std::string> snippets_;

  base::ObserverList<Observer> observers_;
  base::RepeatingTimer otp_expiry_timer_;

  bool is_internal_write_ = false;
  uint64_t next_id_counter_ = 1;

  base::WeakPtrFactory<VeloqClipboardService> weak_factory_{this};
};

}  // namespace veloq

#endif  // CHROME_BROWSER_VELOQ_FEATURES_VELOQ_CLIPBOARD_SERVICE_H_
