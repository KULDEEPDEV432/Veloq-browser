#ifndef CHROME_BROWSER_VELOQ_INTERACTIONS_HOST_VELOQ_INTERACTION_CONFIG_STORE_H_
#define CHROME_BROWSER_VELOQ_INTERACTIONS_HOST_VELOQ_INTERACTION_CONFIG_STORE_H_

#include <map>
#include <set>
#include <string>

#include "base/functional/bind.h"
#include "base/functional/callback.h"
#include "base/files/file_path.h"
#include "base/memory/ref_counted.h"
#include "base/memory/weak_ptr.h"
#include "base/synchronization/lock.h"
#include "base/task/sequenced_task_runner.h"
#include "base/values.h"
#include "url/gurl.h"

namespace veloq {

// Thread-safe, profile-scoped configuration store for Veloq browser-side
// interactions. Persists asynchronously to disk via base::ThreadPool +
// base::ImportantFileWriter (zero UI-thread blocking I/O). Reads user slash
// snippets from VeloqClipVault.json (read-only merge) so snippets edited in
// ClipVault work in Slash Snippets on every webpage.
class VeloqInteractionConfigStore
    : public base::RefCountedThreadSafe<VeloqInteractionConfigStore> {
 public:
  using ConfigCallback =
      base::OnceCallback<void(bool gestures_enabled,
                              bool selection_pill_enabled,
                              bool hover_preconnect_enabled,
                              bool smart_dark_enabled,
                              const std::map<std::string, std::string>&
                                  slash_snippets)>;

  explicit VeloqInteractionConfigStore(const base::FilePath& profile_path);

  // Asynchronously fetches live config + merged slash snippets for |origin|.
  void GetConfigForOrigin(const GURL& origin, ConfigCallback callback);

  // Toggles Smart Dark Mode for |origin| (persisted asynchronously).
  void ToggleSmartDarkForOrigin(const GURL& origin);

  // Updates the global preference toggles (persisted asynchronously).
  void UpdatePreferences(bool gestures_enabled,
                         bool selection_pill_enabled,
                         bool hover_preconnect_enabled);

  // Synchronous snapshot used by the [Sync] mojom method. Reads from the
  // in-memory cache under |lock_| (no disk I/O).
  bool GetSmartDarkForOriginSync(const GURL& origin) const;
  std::map<std::string, std::string> GetSlashSnippetsSync() const;
  bool gestures_enabled() const;
  bool selection_pill_enabled() const;
  bool hover_preconnect_enabled() const;

 private:
  friend class base::RefCountedThreadSafe<VeloqInteractionConfigStore>;
  ~VeloqInteractionConfigStore();

  public:
  struct Config {
    bool gestures_enabled = true;
    bool selection_pill_enabled = true;
    bool hover_preconnect_enabled = true;
    std::set<std::string> smart_dark_enabled_origins;
    std::map<std::string, std::string> slash_snippets;
  };

  // Runs on the file task runner.
  Config LoadConfig();
  void SaveConfigLocked();
  void ScheduleSave();

  base::FilePath profile_path_;
  base::FilePath config_path_;
  base::FilePath clipvault_path_;
  mutable base::Lock lock_;
  Config config_ GUARDED_BY(lock_);
  bool dirty_ GUARDED_BY(lock_) = false;
  scoped_refptr<base::SequencedTaskRunner> file_task_runner_;
  base::WeakPtrFactory<VeloqInteractionConfigStore> weak_factory_{this};
};

}  // namespace veloq

#endif  // CHROME_BROWSER_VELOQ_INTERACTIONS_HOST_VELOQ_INTERACTION_CONFIG_STORE_H_
