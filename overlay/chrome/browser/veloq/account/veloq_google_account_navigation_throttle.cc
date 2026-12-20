#include "chrome/browser/veloq/account/veloq_google_account_navigation_throttle.h"

#include <memory>
#include <string>
#include <string_view>

#include "base/functional/bind.h"
#include "base/memory/weak_ptr.h"
#include "base/strings/string_number_conversions.h"
#include "base/task/sequenced_task_runner.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/veloq/account/veloq_google_account_service.h"
#include "content/public/browser/navigation_controller.h"
#include "content/public/browser/navigation_handle.h"
#include "content/public/browser/navigation_throttle_registry.h"
#include "content/public/browser/web_contents.h"
#include "net/base/url_util.h"
#include "ui/base/page_transition_types.h"
#include "url/gurl.h"

namespace veloq {

namespace {

void RedirectWebContents(base::WeakPtr<content::WebContents> wc,
                         const GURL& target_url) {
  if (!wc) {
    return;
  }
  content::NavigationController::LoadURLParams load_params(target_url);
  load_params.transition_type = ui::PAGE_TRANSITION_AUTO_TOPLEVEL;
  load_params.should_replace_current_entry =
      wc->GetController().GetEntryCount() > 0;
  wc->GetController().LoadURLWithParams(load_params);
}

}  // namespace

// static
void VeloqGoogleAccountNavigationThrottle::MaybeCreateAndAdd(
    content::NavigationThrottleRegistry& registry,
    content::NavigationHandle& handle) {
  if (!handle.IsInPrimaryMainFrame() || handle.IsPost()) {
    return;
  }
  const GURL& url = handle.GetURL();
  if (!url.is_valid() || !url.SchemeIsHTTPOrHTTPS()) {
    return;
  }
  if (!url.DomainIs("google.com") && !url.DomainIs("google.co.in")) {
    return;
  }
  if (url.path() != "/search" && url.path() != "/webhp") {
    return;
  }
  if (url.query().find("veloq_auth_done=1") != std::string_view::npos) {
    return;
  }
  content::WebContents* wc = handle.GetWebContents();
  if (!wc) {
    return;
  }
  Profile* profile = Profile::FromBrowserContext(wc->GetBrowserContext());
  if (!profile || profile->IsOffTheRecord() || profile->IsGuestSession() ||
      profile->IsSystemProfile()) {
    return;
  }
  registry.AddThrottle(
      std::make_unique<VeloqGoogleAccountNavigationThrottle>(registry));
}

VeloqGoogleAccountNavigationThrottle::VeloqGoogleAccountNavigationThrottle(
    content::NavigationThrottleRegistry& registry)
    : content::NavigationThrottle(registry) {}

VeloqGoogleAccountNavigationThrottle::~VeloqGoogleAccountNavigationThrottle() =
    default;

content::NavigationThrottle::ThrottleCheckResult
VeloqGoogleAccountNavigationThrottle::WillStartRequest() {
  content::NavigationHandle* handle = navigation_handle();
  if (!handle || !handle->IsInPrimaryMainFrame() || handle->IsPost()) {
    return PROCEED;
  }
  content::WebContents* wc = handle->GetWebContents();
  if (!wc) {
    return PROCEED;
  }
  Profile* profile = Profile::FromBrowserContext(wc->GetBrowserContext());
  auto* service = VeloqGoogleAccountService::GetForProfile(profile);
  if (!service) {
    return PROCEED;
  }

  const GURL& url = handle->GetURL();

  // Fix Google's broken /webhp redirect (e.g. from in-page account switcher)
  // by syncing the selected account if valid and returning cleanly to New Tab.
  if (url.path() == "/webhp") {
    std::string authuser_str;
    int authuser_val = -1;
    if (net::GetValueForKeyInQuery(url, "authuser", &authuser_str) &&
        base::StringToInt(authuser_str, &authuser_val) && authuser_val >= 0) {
      service->SelectAccountByAuthUserIndex(authuser_val);
    }
    base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
        FROM_HERE, base::BindOnce(&RedirectWebContents, wc->GetWeakPtr(),
                                  GURL("chrome://newtab/")));
    return CANCEL_AND_IGNORE;
  }

  if (url.path() != "/search") {
    return PROCEED;
  }

  service->TrackGoogleWebContents(wc);

  const int desired_authuser = service->GetActiveAuthUserIndex();
  if (desired_authuser < 0) {
    return PROCEED;
  }

  std::string existing_authuser;
  const bool has_existing =
      net::GetValueForKeyInQuery(url, "authuser", &existing_authuser);
  const std::string desired_str = base::NumberToString(desired_authuser);

  const bool needs_rewrite =
      (desired_authuser > 0 && existing_authuser != desired_str) ||
      (desired_authuser == 0 && has_existing && existing_authuser != "0");

  if (!needs_rewrite) {
    return PROCEED;
  }

  GURL target_url =
      net::AppendOrReplaceQueryParameter(url, "authuser", desired_str);
  if (target_url == url || !service->AllowAndRecordAuthRewrite(wc, target_url)) {
    return PROCEED;
  }

  base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE,
      base::BindOnce(&RedirectWebContents, wc->GetWeakPtr(), target_url));
  return CANCEL_AND_IGNORE;
}

const char* VeloqGoogleAccountNavigationThrottle::GetNameForLogging() {
  return "VeloqGoogleAccountNavigationThrottle";
}

}  // namespace veloq