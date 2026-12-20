#ifndef CHROME_BROWSER_VELOQ_VELOQ_SHIELD_BRIDGE_H_
#define CHROME_BROWSER_VELOQ_VELOQ_SHIELD_BRIDGE_H_

#include <cstdint>
#include <string>
#include <vector>

namespace net {
class IsolationInfo;
}  // namespace net

namespace network {
class URLLoaderFactoryBuilder;
}  // namespace network

namespace url {
class Origin;
}  // namespace url

namespace veloq {

struct ShieldStatsSnapshot {
  uint64_t ads_blocked = 0;
  uint64_t trackers_blocked = 0;
  uint64_t bytes_saved = 0;
  uint64_t ms_saved = 0;
  uint64_t fp_normalized = 0;
  uint64_t clipboard_blocked = 0;
  uint64_t safepay_passed = 0;
  uint64_t neutralized_ads = 0;
};

struct PageShieldRules {
  std::string css;
  std::string script;
};

void AttachShieldInterceptor(
    const net::IsolationInfo& isolation_info,
    const url::Origin& request_initiator,
    network::URLLoaderFactoryBuilder& factory_builder);

PageShieldRules GetPageShieldRulesForUrl(const std::string& page_url,
                                         bool is_main_frame = true);

ShieldStatsSnapshot GetLiveShieldStats();
void IncrementNeutralizedAds(int32_t count = 1);
bool SetShieldLevel(int32_t level);
bool SetSafePayMode(bool enable);
bool WhitelistDomain(const std::string& domain);
bool RemoveWhitelistedDomain(const std::string& domain);
std::vector<std::string> GetWhitelistedDomains();
int32_t GetShieldLevel();
bool IsSafePayEnabled();
void FlushShieldState();
bool ReloadFilterLists();
void InvalidateShieldCache();

}  // namespace veloq

#endif  // CHROME_BROWSER_VELOQ_VELOQ_SHIELD_BRIDGE_H_
