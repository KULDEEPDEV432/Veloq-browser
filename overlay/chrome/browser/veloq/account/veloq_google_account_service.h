#ifndef CHROME_BROWSER_VELOQ_ACCOUNT_VELOQ_GOOGLE_ACCOUNT_SERVICE_H_
#define CHROME_BROWSER_VELOQ_ACCOUNT_VELOQ_GOOGLE_ACCOUNT_SERVICE_H_

#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/supports_user_data.h"
#include "base/time/time.h"
#include "base/timer/timer.h"
#include "mojo/public/cpp/bindings/receiver.h"
#include "services/network/public/mojom/cookie_manager.mojom.h"
#include "ui/gfx/image/image.h"

class GURL;
class Profile;
class SkBitmap;

namespace content {
class WebContents;
}

namespace network {
class SimpleURLLoader;
}

namespace veloq {

struct VeloqGoogleAccountInfo {
  std::string name;
  std::string email;
  std::string avatar_url;
  int authuser_index = 0;
};

class VeloqGoogleAccountService
    : public base::SupportsUserData::Data,
      public network::mojom::CookieChangeListener {
 public:
  enum class AuthFlowMode {
    kNone = 0,
    kSignIn = 1,
    kAddAccount = 2,
    kLogout = 3,
  };

  explicit VeloqGoogleAccountService(Profile* profile);
  ~VeloqGoogleAccountService() override;

  VeloqGoogleAccountService(const VeloqGoogleAccountService&) = delete;
  VeloqGoogleAccountService& operator=(const VeloqGoogleAccountService&) =
      delete;

  static VeloqGoogleAccountService* EnsureStarted(Profile* profile);
  static VeloqGoogleAccountService* GetForProfile(Profile* profile);

  void RefreshNow();

  bool HasSignedInAccounts() const { return !accounts_.empty(); }
  const std::vector<VeloqGoogleAccountInfo>& accounts() const {
    return accounts_;
  }
  const VeloqGoogleAccountInfo* GetActiveAccount() const;
  int GetActiveAuthUserIndex() const;

  void SelectAccount(const std::string& email);
  bool SelectAccountByAuthUserIndex(int authuser_index);

  // Signs out ONLY the currently selected account.
  // Returns true if this was the last signed-in account (full web logout).
  bool SignOutSelectedAccount();

  // Clears all local account state ahead of a full Google web logout.
  void ClearAllAccountsForLogout();

  // Watches a Google auth/logout tab and redirects back to Veloq Main Page.
  void WatchAuthTab(content::WebContents* web_contents, AuthFlowMode mode);

  // Tracks open Google Search / AI Mode WebContents (tabs + AI sidebar drawer)
  // so account switches and sign-outs sync live across the browser.
  void TrackGoogleWebContents(content::WebContents* web_contents);

  // Loop-protection guard for NavigationThrottle authuser rewrites.
  bool AllowAndRecordAuthRewrite(content::WebContents* web_contents,
                                 const GURL& target_url);

  gfx::Image GetCachedAvatar(const std::string& avatar_url) const;

  // network::mojom::CookieChangeListener:
  void OnCookieChange(const net::CookieChangeInfo& change) override;

 private:
  class AuthTabWatcher;

  void StartCookieListener();
  void LoadSavedSelectedAccount();
  void OnSavedSelectedAccountLoaded(std::pair<std::string, int> saved);
  void SaveSelectedAccount(const std::string& email, int authuser_index);
  void LoadSignedOutAccounts();
  void OnSignedOutAccountsLoaded(std::set<std::string> emails);
  void SaveSignedOutAccounts();
  void OnAuthFlowCompleted(AuthFlowMode mode);
  void SyncTrackedGoogleTabs();
  void ScheduleRefresh(base::TimeDelta delay);
  void OnListAccountsComplete(std::optional<std::string> body);
  void RebuildVisibleAccountsAndApply();
  void ApplyActiveAccountToProfile();
  void FetchAvatarImage(const std::string& avatar_url);
  void OnAvatarDownloaded(const std::string& avatar_url,
                          std::optional<std::string> body);
  void OnAvatarDecoded(const std::string& avatar_url, const SkBitmap& bitmap);
  void ClearProfileGaiaMetadata();

  raw_ptr<Profile> profile_;
  std::vector<VeloqGoogleAccountInfo> raw_accounts_;
  std::vector<VeloqGoogleAccountInfo> accounts_;
  std::set<std::string> signed_out_emails_;
  std::set<std::string> pre_auth_raw_emails_;
  AuthFlowMode pending_auth_flow_ = AuthFlowMode::kNone;
  std::string selected_email_;
  int selected_authuser_index_ = -1;
  std::string last_applied_avatar_url_;
  std::map<std::string, gfx::Image> avatar_cache_;
  std::map<std::string, std::unique_ptr<network::SimpleURLLoader>>
      avatar_loaders_;
  std::vector<base::WeakPtr<content::WebContents>> tracked_google_tabs_;
  std::map<content::WebContents*, std::pair<std::string, base::TimeTicks>>
      recent_rewrites_;
  std::unique_ptr<AuthTabWatcher> active_auth_watcher_;
  bool listener_started_ = false;
  base::OneShotTimer refresh_timer_;
  std::unique_ptr<network::SimpleURLLoader> list_loader_;
  mojo::Receiver<network::mojom::CookieChangeListener> cookie_receiver_{this};
  base::WeakPtrFactory<VeloqGoogleAccountService> weak_factory_{this};
};

}  // namespace veloq

#endif  // CHROME_BROWSER_VELOQ_ACCOUNT_VELOQ_GOOGLE_ACCOUNT_SERVICE_H_