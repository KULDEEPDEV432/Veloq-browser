#include "chrome/browser/veloq/account/veloq_google_account_service.h"

#include <algorithm>
#include <string_view>
#include <tuple>
#include <utility>

#include "base/containers/span.h"
#include "base/files/file_path.h"
#include "base/files/file_util.h"
#include "base/functional/bind.h"
#include "base/json/json_reader.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/string_split.h"
#include "base/strings/string_util.h"
#include "base/strings/utf_string_conversions.h"
#include "base/task/sequenced_task_runner.h"
#include "base/task/thread_pool.h"
#include "base/values.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/profiles/profile_attributes_entry.h"
#include "chrome/browser/profiles/profile_attributes_storage.h"
#include "chrome/browser/profiles/profile_manager.h"
#include "content/public/browser/navigation_controller.h"
#include "content/public/browser/navigation_handle.h"
#include "content/public/browser/storage_partition.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/web_contents_observer.h"
#include "net/base/url_util.h"
#include "net/cookies/cookie_change_dispatcher.h"
#include "net/cookies/site_for_cookies.h"
#include "net/traffic_annotation/network_traffic_annotation.h"
#include "services/data_decoder/public/cpp/decode_image.h"
#include "services/network/public/cpp/resource_request.h"
#include "services/network/public/cpp/shared_url_loader_factory.h"
#include "services/network/public/cpp/simple_url_loader.h"
#include "third_party/skia/include/core/SkBitmap.h"
#include "ui/base/page_transition_types.h"
#include "ui/gfx/geometry/size.h"
#include "url/gurl.h"

namespace veloq {

namespace {

const void* const kVeloqGoogleAccountServiceKey =
    &kVeloqGoogleAccountServiceKey;

constexpr char kListAccountsUrl[] =
    "https://accounts.google.com/ListAccounts?gpsia=1&source=ChromiumBrowser&json=standard";

constexpr net::NetworkTrafficAnnotationTag kVeloqAccountTrafficAnnotation =
    net::DefineNetworkTrafficAnnotation("veloq_google_account_sync", R"(
      semantics {
        sender: "Veloq Profile Avatar Sync"
        description:
          "Checks active Google web session accounts and downloads profile "
          "photos so the selected account displays on the toolbar avatar and "
          "stays synchronized with Google Search and AI Mode."
        trigger:
          "Browser startup, Google account cookie changes, or opening the "
          "Veloq profile menu."
        data: "Google session cookies for accounts.google.com."
        destination: GOOGLE_OWNED_SERVICE
      }
      policy {
        cookies_allowed: YES
        cookies_store: "user"
        setting: "Automatically active when signed in to Google on the web."
        policy_exception_justification: "Not implemented."
      })");

ProfileAttributesEntry* GetEntryForProfile(Profile* profile) {
  if (!profile || !g_browser_process || !g_browser_process->profile_manager()) {
    return nullptr;
  }
  return g_browser_process->profile_manager()
      ->GetProfileAttributesStorage()
      .GetProfileAttributesWithPath(profile->GetPath());
}

std::string NormalizeAvatarUrl(std::string url) {
  if (url.empty()) {
    return url;
  }
  if (base::StartsWith(url, "//")) {
    url = "https:" + url;
  }
  base::ReplaceFirstSubstringAfterOffset(&url, 0, "/s48-", "/s128-");
  base::ReplaceFirstSubstringAfterOffset(&url, 0, "/s64-", "/s128-");
  base::ReplaceFirstSubstringAfterOffset(&url, 0, "=s48-", "=s128-");
  base::ReplaceFirstSubstringAfterOffset(&url, 0, "=s64-", "=s128-");
  return url;
}

std::pair<std::string, int> ReadSelectedAccountFromDisk(
    const base::FilePath& path) {
  std::string content;
  if (!base::ReadFileToString(path, &content)) {
    return {std::string(), -1};
  }
  std::vector<std::string> lines = base::SplitString(
      content, "\r\n", base::TRIM_WHITESPACE, base::SPLIT_WANT_NONEMPTY);
  if (lines.empty()) {
    return {std::string(), -1};
  }
  int authuser = -1;
  if (lines.size() >= 2) {
    base::StringToInt(lines[1], &authuser);
  }
  return {lines[0], authuser};
}

void WriteStringToDisk(const base::FilePath& path, const std::string& content) {
  std::ignore = base::WriteFile(path, content);
}

std::set<std::string> ReadEmailSetFromDisk(const base::FilePath& path) {
  std::set<std::string> result;
  std::string content;
  if (!base::ReadFileToString(path, &content)) {
    return result;
  }
  for (std::string_view line : base::SplitStringPiece(
           content, "\r\n", base::TRIM_WHITESPACE, base::SPLIT_WANT_NONEMPTY)) {
    result.insert(base::ToLowerASCII(line));
  }
  return result;
}

bool IsGoogleSearchUrl(const GURL& url) {
  if (!url.is_valid() || !url.SchemeIsHTTPOrHTTPS()) {
    return false;
  }
  if (!url.DomainIs("google.com") && !url.DomainIs("google.co.in")) {
    return false;
  }
  return url.path() == "/search";
}

}  // namespace

class VeloqGoogleAccountService::AuthTabWatcher
    : public content::WebContentsObserver {
 public:
  AuthTabWatcher(content::WebContents* web_contents,
                 base::WeakPtr<VeloqGoogleAccountService> service,
                 AuthFlowMode mode)
      : content::WebContentsObserver(web_contents),
        service_(std::move(service)),
        mode_(mode) {}

  ~AuthTabWatcher() override = default;

  void DidFinishNavigation(
      content::NavigationHandle* navigation_handle) override {
    if (triggered_ || !navigation_handle ||
        !navigation_handle->IsInPrimaryMainFrame() ||
        !navigation_handle->HasCommitted()) {
      return;
    }

    const GURL& url = navigation_handle->GetURL();
    if (url.DomainIs("accounts.google.com")) {
      saw_accounts_page_ = true;
      return;
    }

    // Do not interrupt intermediate Google auth/consent/2FA pages.
    if (url.DomainIs("accounts.youtube.com") ||
        url.DomainIs("gds.google.com") ||
        url.DomainIs("consent.google.com") ||
        url.DomainIs("myaccount.google.com")) {
      return;
    }

    const bool has_done_marker =
        url.query().find("veloq_auth_done=1") != std::string_view::npos;
    const bool is_google_home =
        saw_accounts_page_ &&
        (url.DomainIs("google.com") || url.DomainIs("google.co.in")) &&
        (url.path().empty() || url.path() == "/" || url.path() == "/webhp");

    if (!has_done_marker && !is_google_home) {
      return;
    }

    triggered_ = true;
    base::WeakPtr<content::WebContents> wc =
        web_contents() ? web_contents()->GetWeakPtr()
                       : base::WeakPtr<content::WebContents>();
    Observe(nullptr);

    base::WeakPtr<VeloqGoogleAccountService> svc = service_;
    AuthFlowMode completed_mode = mode_;
    base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
        FROM_HERE,
        base::BindOnce(
            [](base::WeakPtr<content::WebContents> contents,
               base::WeakPtr<VeloqGoogleAccountService> service,
               AuthFlowMode mode) {
              if (service) {
                service->OnAuthFlowCompleted(mode);
              }
              if (contents) {
                content::NavigationController::LoadURLParams load_params(
                    GURL("chrome://newtab/"));
                load_params.transition_type = ui::PAGE_TRANSITION_AUTO_TOPLEVEL;
                load_params.should_replace_current_entry =
                    contents->GetController().GetEntryCount() > 0;
                contents->GetController().LoadURLWithParams(load_params);
              }
            },
            wc, svc, completed_mode));
  }

 private:
  base::WeakPtr<VeloqGoogleAccountService> service_;
  AuthFlowMode mode_;
  bool saw_accounts_page_ = false;
  bool triggered_ = false;
};

VeloqGoogleAccountService::VeloqGoogleAccountService(Profile* profile)
    : profile_(profile) {
  StartCookieListener();
  LoadSavedSelectedAccount();
  LoadSignedOutAccounts();
  ScheduleRefresh(base::Milliseconds(350));
}

VeloqGoogleAccountService::~VeloqGoogleAccountService() = default;

// static
VeloqGoogleAccountService* VeloqGoogleAccountService::EnsureStarted(
    Profile* profile) {
  if (!profile || profile->IsOffTheRecord() || profile->IsGuestSession() ||
      profile->IsSystemProfile()) {
    return nullptr;
  }
  auto* existing = static_cast<VeloqGoogleAccountService*>(
      profile->GetUserData(kVeloqGoogleAccountServiceKey));
  if (existing) {
    return existing;
  }
  auto service = std::make_unique<VeloqGoogleAccountService>(profile);
  auto* raw_ptr_service = service.get();
  profile->SetUserData(kVeloqGoogleAccountServiceKey, std::move(service));
  return raw_ptr_service;
}

// static
VeloqGoogleAccountService* VeloqGoogleAccountService::GetForProfile(
    Profile* profile) {
  return EnsureStarted(profile);
}

void VeloqGoogleAccountService::LoadSavedSelectedAccount() {
  if (!profile_) {
    return;
  }
  base::FilePath path =
      profile_->GetPath().AppendASCII("veloq_selected_account.txt");
  base::ThreadPool::PostTaskAndReplyWithResult(
      FROM_HERE, {base::MayBlock(), base::TaskPriority::USER_VISIBLE},
      base::BindOnce(&ReadSelectedAccountFromDisk, path),
      base::BindOnce(&VeloqGoogleAccountService::OnSavedSelectedAccountLoaded,
                     weak_factory_.GetWeakPtr()));
}

void VeloqGoogleAccountService::OnSavedSelectedAccountLoaded(
    std::pair<std::string, int> saved) {
  if (selected_email_.empty() && !saved.first.empty()) {
    selected_email_ = std::move(saved.first);
    if (selected_authuser_index_ < 0 && saved.second >= 0) {
      selected_authuser_index_ = saved.second;
    }
    ApplyActiveAccountToProfile();
  }
}

void VeloqGoogleAccountService::SaveSelectedAccount(const std::string& email,
                                                    int authuser_index) {
  if (!profile_) {
    return;
  }
  std::string payload = email;
  if (!email.empty() && authuser_index >= 0) {
    payload += "\n" + base::NumberToString(authuser_index);
  }
  base::FilePath path =
      profile_->GetPath().AppendASCII("veloq_selected_account.txt");
  base::ThreadPool::PostTask(
      FROM_HERE, {base::MayBlock(), base::TaskPriority::BEST_EFFORT},
      base::BindOnce(&WriteStringToDisk, path, std::move(payload)));
}

void VeloqGoogleAccountService::LoadSignedOutAccounts() {
  if (!profile_) {
    return;
  }
  base::FilePath path =
      profile_->GetPath().AppendASCII("veloq_signed_out_accounts.txt");
  base::ThreadPool::PostTaskAndReplyWithResult(
      FROM_HERE, {base::MayBlock(), base::TaskPriority::USER_VISIBLE},
      base::BindOnce(&ReadEmailSetFromDisk, path),
      base::BindOnce(&VeloqGoogleAccountService::OnSignedOutAccountsLoaded,
                     weak_factory_.GetWeakPtr()));
}

void VeloqGoogleAccountService::OnSignedOutAccountsLoaded(
    std::set<std::string> emails) {
  if (emails.empty()) {
    return;
  }
  signed_out_emails_.insert(emails.begin(), emails.end());
  if (!raw_accounts_.empty()) {
    RebuildVisibleAccountsAndApply();
  }
}

void VeloqGoogleAccountService::SaveSignedOutAccounts() {
  if (!profile_) {
    return;
  }
  std::string joined;
  for (const auto& email : signed_out_emails_) {
    if (!joined.empty()) {
      joined.push_back('\n');
    }
    joined += email;
  }
  base::FilePath path =
      profile_->GetPath().AppendASCII("veloq_signed_out_accounts.txt");
  base::ThreadPool::PostTask(
      FROM_HERE, {base::MayBlock(), base::TaskPriority::BEST_EFFORT},
      base::BindOnce(&WriteStringToDisk, path, std::move(joined)));
}

void VeloqGoogleAccountService::WatchAuthTab(content::WebContents* web_contents,
                                             AuthFlowMode mode) {
  if (!web_contents || mode == AuthFlowMode::kNone) {
    return;
  }
  pending_auth_flow_ = mode;
  pre_auth_raw_emails_.clear();
  for (const auto& acc : raw_accounts_) {
    pre_auth_raw_emails_.insert(base::ToLowerASCII(acc.email));
  }
  active_auth_watcher_ = std::make_unique<AuthTabWatcher>(
      web_contents, weak_factory_.GetWeakPtr(), mode);
}

void VeloqGoogleAccountService::OnAuthFlowCompleted(AuthFlowMode mode) {
  active_auth_watcher_.reset();
  if (mode == AuthFlowMode::kLogout) {
    ClearAllAccountsForLogout();
  }
  RefreshNow();
  ScheduleRefresh(base::Milliseconds(700));
}

void VeloqGoogleAccountService::TrackGoogleWebContents(
    content::WebContents* web_contents) {
  if (!web_contents) {
    return;
  }
  std::erase_if(tracked_google_tabs_,
                [](const base::WeakPtr<content::WebContents>& wc) {
                  return !wc;
                });
  for (const auto& wc : tracked_google_tabs_) {
    if (wc.get() == web_contents) {
      return;
    }
  }
  tracked_google_tabs_.push_back(web_contents->GetWeakPtr());
}

bool VeloqGoogleAccountService::AllowAndRecordAuthRewrite(
    content::WebContents* web_contents,
    const GURL& target_url) {
  if (!web_contents) {
    return false;
  }
  const base::TimeTicks now = base::TimeTicks::Now();
  auto it = recent_rewrites_.find(web_contents);
  if (it != recent_rewrites_.end() &&
      it->second.first == target_url.spec() &&
      (now - it->second.second) < base::Seconds(3)) {
    return false;
  }
  recent_rewrites_[web_contents] = {target_url.spec(), now};
  return true;
}

void VeloqGoogleAccountService::SyncTrackedGoogleTabs() {
  std::erase_if(tracked_google_tabs_,
                [](const base::WeakPtr<content::WebContents>& wc) {
                  return !wc;
                });

  const int desired_authuser = GetActiveAuthUserIndex();
  for (const auto& wc : tracked_google_tabs_) {
    if (!wc) {
      continue;
    }
    const GURL current_url = wc->GetLastCommittedURL();
    if (!IsGoogleSearchUrl(current_url)) {
      continue;
    }

    GURL target_url = current_url;
    if (desired_authuser >= 0) {
      std::string existing;
      net::GetValueForKeyInQuery(current_url, "authuser", &existing);
      const std::string desired_str = base::NumberToString(desired_authuser);
      if (existing == desired_str) {
        continue;
      }
      target_url = net::AppendOrReplaceQueryParameter(current_url, "authuser",
                                                      desired_str);
    } else {
      std::string existing;
      if (!net::GetValueForKeyInQuery(current_url, "authuser", &existing)) {
        continue;
      }
      target_url = net::AppendOrReplaceQueryParameter(current_url, "authuser",
                                                      std::nullopt);
    }

    if (target_url == current_url ||
        !AllowAndRecordAuthRewrite(wc.get(), target_url)) {
      continue;
    }

    content::NavigationController::LoadURLParams load_params(target_url);
    load_params.transition_type = ui::PAGE_TRANSITION_RELOAD;
    load_params.should_replace_current_entry =
        wc->GetController().GetEntryCount() > 0;
    wc->GetController().LoadURLWithParams(load_params);
  }
}

const VeloqGoogleAccountInfo* VeloqGoogleAccountService::GetActiveAccount()
    const {
  if (accounts_.empty()) {
    return nullptr;
  }
  if (!selected_email_.empty()) {
    for (const auto& acc : accounts_) {
      if (base::EqualsCaseInsensitiveASCII(acc.email, selected_email_)) {
        return &acc;
      }
    }
  }
  return &accounts_.front();
}

int VeloqGoogleAccountService::GetActiveAuthUserIndex() const {
  if (const auto* active = GetActiveAccount()) {
    return active->authuser_index;
  }
  return selected_authuser_index_;
}

void VeloqGoogleAccountService::SelectAccount(const std::string& email) {
  if (email.empty()) {
    return;
  }
  selected_email_ = email;
  last_applied_avatar_url_.clear();

  int authuser_idx = -1;
  for (const auto& acc : accounts_) {
    if (base::EqualsCaseInsensitiveASCII(acc.email, email)) {
      authuser_idx = acc.authuser_index;
      break;
    }
  }
  if (authuser_idx >= 0) {
    selected_authuser_index_ = authuser_idx;
  }
  SaveSelectedAccount(email, selected_authuser_index_);
  ApplyActiveAccountToProfile();
  SyncTrackedGoogleTabs();
}

bool VeloqGoogleAccountService::SelectAccountByAuthUserIndex(
    int authuser_index) {
  if (authuser_index < 0) {
    return false;
  }
  for (const auto& acc : accounts_) {
    if (acc.authuser_index == authuser_index) {
      SelectAccount(acc.email);
      return true;
    }
  }
  return false;
}

void VeloqGoogleAccountService::ClearAllAccountsForLogout() {
  signed_out_emails_.clear();
  selected_email_.clear();
  selected_authuser_index_ = -1;
  raw_accounts_.clear();
  accounts_.clear();
  SaveSignedOutAccounts();
  SaveSelectedAccount(std::string(), -1);
  ClearProfileGaiaMetadata();
}

bool VeloqGoogleAccountService::SignOutSelectedAccount() {
  const VeloqGoogleAccountInfo* active = GetActiveAccount();
  if (!active) {
    return false;
  }

  // Last remaining visible account -> full Google web logout.
  if (accounts_.size() <= 1) {
    ClearAllAccountsForLogout();
    return true;
  }

  // Sign out ONLY this selected account in Veloq and immediately move both the
  // toolbar avatar and any open Search / AI Mode tabs to the remaining account.
  signed_out_emails_.insert(base::ToLowerASCII(active->email));
  SaveSignedOutAccounts();

  selected_email_.clear();
  selected_authuser_index_ = -1;
  last_applied_avatar_url_.clear();
  RebuildVisibleAccountsAndApply();

  if (const auto* next_active = GetActiveAccount()) {
    selected_email_ = next_active->email;
    selected_authuser_index_ = next_active->authuser_index;
    SaveSelectedAccount(selected_email_, selected_authuser_index_);
  }
  SyncTrackedGoogleTabs();
  return false;
}

gfx::Image VeloqGoogleAccountService::GetCachedAvatar(
    const std::string& avatar_url) const {
  auto it = avatar_cache_.find(avatar_url);
  if (it != avatar_cache_.end()) {
    return it->second;
  }
  return gfx::Image();
}

void VeloqGoogleAccountService::StartCookieListener() {
  if (listener_started_ || !profile_) {
    return;
  }
  content::StoragePartition* partition = profile_->GetDefaultStoragePartition();
  if (!partition) {
    return;
  }
  auto* cookie_manager = partition->GetCookieManagerForBrowserProcess();
  if (!cookie_manager) {
    return;
  }
  listener_started_ = true;
  cookie_manager->AddCookieChangeListener(
      GURL("https://accounts.google.com"), std::nullopt,
      cookie_receiver_.BindNewPipeAndPassRemote());
}

void VeloqGoogleAccountService::OnCookieChange(
    const net::CookieChangeInfo& change) {
  ScheduleRefresh(base::Milliseconds(500));
}

void VeloqGoogleAccountService::ScheduleRefresh(base::TimeDelta delay) {
  refresh_timer_.Start(FROM_HERE, delay,
                       base::BindOnce(&VeloqGoogleAccountService::RefreshNow,
                                      weak_factory_.GetWeakPtr()));
}

void VeloqGoogleAccountService::RefreshNow() {
  if (!profile_) {
    return;
  }
  content::StoragePartition* partition = profile_->GetDefaultStoragePartition();
  if (!partition) {
    return;
  }
  auto factory = partition->GetURLLoaderFactoryForBrowserProcess();
  if (!factory) {
    return;
  }

  auto request = std::make_unique<network::ResourceRequest>();
  request->url = GURL(kListAccountsUrl);
  request->method = "POST";
  request->credentials_mode = network::mojom::CredentialsMode::kInclude;
  request->site_for_cookies = net::SiteForCookies::FromUrl(request->url);
  request->headers.SetHeader("Origin", "https://accounts.google.com");

  list_loader_ = network::SimpleURLLoader::Create(
      std::move(request), kVeloqAccountTrafficAnnotation);
  list_loader_->AttachStringForUpload(" ", "application/x-www-form-urlencoded");
  list_loader_->DownloadToString(
      factory.get(),
      base::BindOnce(&VeloqGoogleAccountService::OnListAccountsComplete,
                     weak_factory_.GetWeakPtr()),
      128 * 1024);
}

void VeloqGoogleAccountService::OnListAccountsComplete(
    std::optional<std::string> body) {
  list_loader_.reset();
  if (!body || body->empty()) {
    return;
  }

  std::string_view json_view(*body);
  if (base::StartsWith(json_view, ")]}'")) {
    json_view.remove_prefix(4);
    json_view = base::TrimWhitespaceASCII(json_view, base::TRIM_LEADING);
  }

  std::optional<base::Value> parsed =
      base::JSONReader::Read(json_view, base::JSON_PARSE_RFC);
  if (!parsed || !parsed->is_list()) {
    return;
  }

  const auto& root_list = parsed->GetList();
  if (root_list.size() < 2 || !root_list[1].is_list()) {
    return;
  }

  std::vector<VeloqGoogleAccountInfo> active_accounts;
  int list_idx = 0;
  for (const base::Value& item : root_list[1].GetList()) {
    const int current_idx = list_idx++;
    if (!item.is_list()) {
      continue;
    }
    const auto& acc = item.GetList();
    if (acc.size() < 5 || !acc[3].is_string()) {
      continue;
    }
    if (acc.size() > 9 && acc[9].is_int() && acc[9].GetInt() == 0) {
      continue;
    }
    if (acc.size() > 14 && acc[14].is_int() && acc[14].GetInt() == 1) {
      continue;
    }
    VeloqGoogleAccountInfo info;
    if (acc[2].is_string()) {
      info.name = acc[2].GetString();
    }
    info.email = acc[3].GetString();
    if (acc[4].is_string()) {
      info.avatar_url = NormalizeAvatarUrl(acc[4].GetString());
    }
    info.authuser_index = current_idx;
    if (!info.email.empty()) {
      active_accounts.push_back(std::move(info));
    }
  }

  raw_accounts_ = std::move(active_accounts);

  if (raw_accounts_.empty()) {
    ClearAllAccountsForLogout();
    pending_auth_flow_ = AuthFlowMode::kNone;
    return;
  }

  bool selection_changed = false;
  if (pending_auth_flow_ == AuthFlowMode::kSignIn ||
      pending_auth_flow_ == AuthFlowMode::kAddAccount) {
    std::string newly_added_email;
    int newly_added_authuser = -1;
    for (const auto& acc : raw_accounts_) {
      std::string lower = base::ToLowerASCII(acc.email);
      if (pre_auth_raw_emails_.find(lower) == pre_auth_raw_emails_.end()) {
        newly_added_email = acc.email;
        newly_added_authuser = acc.authuser_index;
        signed_out_emails_.erase(lower);
      }
    }
    if (!newly_added_email.empty()) {
      selected_email_ = newly_added_email;
      selected_authuser_index_ = newly_added_authuser;
      last_applied_avatar_url_.clear();
      SaveSelectedAccount(selected_email_, selected_authuser_index_);
      SaveSignedOutAccounts();
      pending_auth_flow_ = AuthFlowMode::kNone;
      selection_changed = true;
    } else if (!active_auth_watcher_ && !signed_out_emails_.empty()) {
      // User re-signed into an account previously signed out locally.
      std::string restored_email = *signed_out_emails_.begin();
      signed_out_emails_.clear();
      SaveSignedOutAccounts();
      for (const auto& acc : raw_accounts_) {
        if (base::EqualsCaseInsensitiveASCII(acc.email, restored_email)) {
          selected_email_ = acc.email;
          selected_authuser_index_ = acc.authuser_index;
          SaveSelectedAccount(selected_email_, selected_authuser_index_);
          selection_changed = true;
          break;
        }
      }
      pending_auth_flow_ = AuthFlowMode::kNone;
    } else if (!active_auth_watcher_) {
      pending_auth_flow_ = AuthFlowMode::kNone;
    }
  }

  RebuildVisibleAccountsAndApply();
  if (selection_changed) {
    SyncTrackedGoogleTabs();
  }
}

void VeloqGoogleAccountService::RebuildVisibleAccountsAndApply() {
  accounts_.clear();
  for (const auto& acc : raw_accounts_) {
    if (signed_out_emails_.find(base::ToLowerASCII(acc.email)) ==
        signed_out_emails_.end()) {
      accounts_.push_back(acc);
    }
  }

  if (accounts_.empty()) {
    selected_authuser_index_ = -1;
    ClearProfileGaiaMetadata();
    return;
  }

  if (const auto* active = GetActiveAccount()) {
    if (selected_authuser_index_ != active->authuser_index) {
      selected_authuser_index_ = active->authuser_index;
      SaveSelectedAccount(active->email, selected_authuser_index_);
    }
  }

  for (const auto& acc : accounts_) {
    if (!acc.avatar_url.empty() &&
        avatar_cache_.find(acc.avatar_url) == avatar_cache_.end()) {
      FetchAvatarImage(acc.avatar_url);
    }
  }

  ApplyActiveAccountToProfile();
}

void VeloqGoogleAccountService::ApplyActiveAccountToProfile() {
  const VeloqGoogleAccountInfo* active = GetActiveAccount();
  if (!active) {
    ClearProfileGaiaMetadata();
    return;
  }

  ProfileAttributesEntry* entry = GetEntryForProfile(profile_);
  if (!entry) {
    return;
  }

  const std::string& display_name =
      !active->name.empty() ? active->name : active->email;
  entry->SetGAIAName(base::UTF8ToUTF16(display_name));

  if (active->avatar_url.empty()) {
    last_applied_avatar_url_.clear();
    entry->SetIsUsingGAIAPicture(false);
    return;
  }

  auto it = avatar_cache_.find(active->avatar_url);
  if (it != avatar_cache_.end() && !it->second.IsEmpty()) {
    if (last_applied_avatar_url_ != active->avatar_url ||
        !entry->IsUsingGAIAPicture()) {
      last_applied_avatar_url_ = active->avatar_url;
      entry->SetGAIAPicture(active->avatar_url, it->second);
      entry->SetIsUsingGAIAPicture(true);
    }
  } else {
    FetchAvatarImage(active->avatar_url);
  }
}

void VeloqGoogleAccountService::FetchAvatarImage(
    const std::string& avatar_url) {
  if (!profile_ || avatar_url.empty()) {
    return;
  }
  if (avatar_loaders_.find(avatar_url) != avatar_loaders_.end()) {
    return;
  }
  content::StoragePartition* partition = profile_->GetDefaultStoragePartition();
  if (!partition) {
    return;
  }
  auto factory = partition->GetURLLoaderFactoryForBrowserProcess();
  if (!factory) {
    return;
  }

  auto request = std::make_unique<network::ResourceRequest>();
  request->url = GURL(avatar_url);
  request->credentials_mode = network::mojom::CredentialsMode::kOmit;

  auto loader = network::SimpleURLLoader::Create(
      std::move(request), kVeloqAccountTrafficAnnotation);
  auto* raw_loader = loader.get();
  avatar_loaders_[avatar_url] = std::move(loader);

  raw_loader->DownloadToString(
      factory.get(),
      base::BindOnce(&VeloqGoogleAccountService::OnAvatarDownloaded,
                     weak_factory_.GetWeakPtr(), avatar_url),
      512 * 1024);
}

void VeloqGoogleAccountService::OnAvatarDownloaded(
    const std::string& avatar_url,
    std::optional<std::string> body) {
  avatar_loaders_.erase(avatar_url);
  if (!body || body->empty()) {
    return;
  }

  data_decoder::DecodeImageIsolated(
      base::as_byte_span(*body), data_decoder::mojom::ImageCodec::kDefault,
      /*shrink_to_fit=*/true, data_decoder::kDefaultMaxSizeInBytes,
      gfx::Size(),
      base::BindOnce(&VeloqGoogleAccountService::OnAvatarDecoded,
                     weak_factory_.GetWeakPtr(), avatar_url));
}

void VeloqGoogleAccountService::OnAvatarDecoded(const std::string& avatar_url,
                                                const SkBitmap& bitmap) {
  if (bitmap.drawsNothing()) {
    return;
  }
  avatar_cache_[avatar_url] = gfx::Image::CreateFrom1xBitmap(bitmap);

  const VeloqGoogleAccountInfo* active = GetActiveAccount();
  if (active && active->avatar_url == avatar_url) {
    ApplyActiveAccountToProfile();
  }
}

void VeloqGoogleAccountService::ClearProfileGaiaMetadata() {
  last_applied_avatar_url_.clear();
  if (ProfileAttributesEntry* entry = GetEntryForProfile(profile_)) {
    entry->SetIsUsingGAIAPicture(false);
    entry->SetGAIAName(std::u16string());
  }
}

}  // namespace veloq