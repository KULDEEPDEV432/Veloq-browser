#ifndef CHROME_BROWSER_VELOQ_ACCOUNT_VELOQ_GOOGLE_ACCOUNT_NAVIGATION_THROTTLE_H_
#define CHROME_BROWSER_VELOQ_ACCOUNT_VELOQ_GOOGLE_ACCOUNT_NAVIGATION_THROTTLE_H_

#include "content/public/browser/navigation_throttle.h"

namespace content {
class NavigationHandle;
class NavigationThrottleRegistry;
}  // namespace content

namespace veloq {

class VeloqGoogleAccountNavigationThrottle : public content::NavigationThrottle {
 public:
  static void MaybeCreateAndAdd(content::NavigationThrottleRegistry& registry,
                                content::NavigationHandle& handle);

  explicit VeloqGoogleAccountNavigationThrottle(
      content::NavigationThrottleRegistry& registry);
  ~VeloqGoogleAccountNavigationThrottle() override;

  VeloqGoogleAccountNavigationThrottle(
      const VeloqGoogleAccountNavigationThrottle&) = delete;
  VeloqGoogleAccountNavigationThrottle& operator=(
      const VeloqGoogleAccountNavigationThrottle&) = delete;

  // content::NavigationThrottle:
  ThrottleCheckResult WillStartRequest() override;
  const char* GetNameForLogging() override;
};

}  // namespace veloq

#endif  // CHROME_BROWSER_VELOQ_ACCOUNT_VELOQ_GOOGLE_ACCOUNT_NAVIGATION_THROTTLE_H_