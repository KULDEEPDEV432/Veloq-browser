#include "chrome/browser/veloq/veloq_shield_bridge.h"

#include <atomic>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>

#include "base/base_paths.h"
#include "base/containers/lru_cache.h"
#include "base/files/file_path.h"
#include "base/files/file_util.h"
#include "base/files/important_file_writer.h"
#include "base/functional/bind.h"
#include "base/json/json_reader.h"
#include "base/json/json_writer.h"
#include "base/logging.h"
#include "base/memory/self_deleting.h"
#include "base/native_library.h"
#include "base/no_destructor.h"
#include "base/path_service.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/string_util.h"
#include "base/synchronization/lock.h"
#include "base/task/sequenced_task_runner.h"
#include "base/task/thread_pool.h"
#include "base/values.h"
#include "chrome/common/chrome_paths.h"
#include "mojo/public/cpp/bindings/pending_receiver.h"
#include "mojo/public/cpp/bindings/pending_remote.h"
#include "mojo/public/cpp/bindings/remote.h"
#include "net/base/isolation_info.h"
#include "net/base/net_errors.h"
#include "services/network/public/cpp/resource_request.h"
#include "services/network/public/cpp/self_deleting_url_loader_factory.h"
#include "services/network/public/cpp/url_loader_completion_status.h"
#include "services/network/public/cpp/url_loader_factory_builder.h"
#include "services/network/public/mojom/fetch_api.mojom.h"
#include "url/gurl.h"
#include "url/origin.h"

namespace veloq {
namespace {

using InitShieldEngineFn = int32_t (*)();
using UpdateFilterListsFn = int32_t (*)(const char* rules_text);
using LoadResourcesJsonFn = int32_t (*)(const char* resources_json);
using ShouldBlockRequestFn = bool (*)(const char* url,
                                      const char* source_url,
                                      const char* request_type);
using GetPageShieldPayloadFn = char* (*)(const char* page_url);
using FreeCStringFn = void (*)(char* ptr);
using GetLiveStatsFn = ShieldStatsSnapshot (*)();
using SetShieldLevelFn = int32_t (*)(int32_t level);
using SetSafePayModeFn = int32_t (*)(bool enable);

inline bool IsInternalOrNonWebScheme(std::string_view url) {
  if (url.starts_with("chrome://") || url.starts_with("veloq://") ||
      url.starts_with("chrome-extension://") ||
      url.starts_with("devtools://") || url.starts_with("data:") ||
      url.starts_with("blob:") || url.starts_with("about:") ||
      url.starts_with("file:") || url.starts_with("chrome-untrusted://") ||
      url.starts_with("javascript:")) {
    return true;
  }
  if (!url.starts_with("http://") && !url.starts_with("https://")) {
    return true;
  }
  return false;
}

// Live counter for ads neutralized by the DOM-level YouTube/Google
// neutralizer (tracked separately from the Rust network blocker).
std::atomic<uint64_t> g_neutralized_ads{0};


class RustShieldEngine {
 public:
  static RustShieldEngine& GetInstance() {
    static base::NoDestructor<RustShieldEngine> instance;
    return *instance;
  }

  RustShieldEngine() = default;

  void EnsureInitialized() {
    bool expected = false;
    if (!init_started_.compare_exchange_strong(expected, true,
                                               std::memory_order_acq_rel)) {
      return;
    }

    base::ThreadPool::PostTask(
        FROM_HERE, {base::MayBlock(), base::TaskPriority::USER_BLOCKING},
        base::BindOnce(&RustShieldEngine::LoadOnBackgroundThread,
                       base::Unretained(this)));
  }

  void InvalidateCache() {
    base::AutoLock lock(cache_lock_);
    payload_cache_.Clear();
  }

  static bool IsGoogleIntegrityBypassUrl(const GURL& url) {
    if (!url.is_valid()) return false;
    if (url.DomainIs("recaptcha.net") || url.DomainIs("gstatic.com") ||
        url.DomainIs("accounts.google.com") || url.DomainIs("apis.google.com") ||
        url.DomainIs("ogs.google.com") || url.DomainIs("googleusercontent.com") ||
        url.DomainIs("fonts.googleapis.com")) {
      return true;
    }
    const std::string host(url.host());
    if (host == "google.com" || host == "www.google.com" ||
        host == "google.co.in" || host == "www.google.co.in") {
      const std::string path(url.path());
      if (!path.starts_with("/aclk") && !path.starts_with("/pagead") &&
          !path.starts_with("/ptracking") && !path.starts_with("/ads/")) {
        return true;
      }
    }
    return false;
  }

  static bool IsCaptchaPageUrl(const GURL& url) {
    if (!url.is_valid()) return false;
    const std::string path(url.path());
    return url.DomainIs("recaptcha.net") ||
           path.starts_with("/sorry") || path.starts_with("/recaptcha");
  }

  bool ShouldBlockFast(const GURL& req_url,
                       const std::string& source_url,
                       const char* request_type) const {
    if (!ready_.load(std::memory_order_acquire) || !fn_should_block_) {
      return false;
    }
    if (IsGoogleIntegrityBypassUrl(req_url)) {
      return false;
    }
    const bool check_allow = has_domains_.load(std::memory_order_acquire);
    if (check_allow && Allowed(req_url)) {
      return false;
    }
    if (!source_url.empty()) {
      const bool maybe_captcha =
          source_url.find("/sorry") != std::string::npos ||
          source_url.find("recaptcha") != std::string::npos;
      if (check_allow || maybe_captcha) {
        GURL src_url(source_url);
        if ((maybe_captcha && IsCaptchaPageUrl(src_url)) ||
            (check_allow && Allowed(src_url))) {
          return false;
        }
      }
    }
    return fn_should_block_(req_url.spec().c_str(), source_url.c_str(),
                            request_type);
  }

  bool ShouldBlock(const std::string& url,
                   const std::string& source_url,
                   const char* request_type) const {
    if (IsInternalOrNonWebScheme(url)) return false;
    if (!ready_.load(std::memory_order_acquire) || !fn_should_block_) return false;
    GURL req_url(url);
    GURL src_url(source_url);
    if (IsGoogleIntegrityBypassUrl(req_url) || IsCaptchaPageUrl(src_url) ||
        Allowed(req_url) || Allowed(src_url)) {
      return false;
    }
    return fn_should_block_(url.c_str(), source_url.c_str(), request_type);
  }

  PageShieldRules GetPayloadForUrl(const std::string& page_url,
                                   bool is_main_frame = true) {
    if (page_url.empty() || IsInternalOrNonWebScheme(page_url) ||
        Allowed(GURL(page_url))) {
      return PageShieldRules{};
    }
    GURL parsed_url(page_url);
    if (IsGoogleIntegrityBypassUrl(parsed_url) || IsCaptchaPageUrl(parsed_url)) {
      return PageShieldRules{};
    }
    std::string host = std::string(parsed_url.host());
    auto cache_key =
        std::make_pair(host.empty() ? page_url : host, is_main_frame);

    // Thread-safe 256-entry LRU cache check
    {
      base::AutoLock lock(cache_lock_);
      auto it = payload_cache_.Get(cache_key);
      if (it != payload_cache_.end()) {
        return it->second;
      }
    }

    PageShieldRules out;
    if (!ready_.load(std::memory_order_acquire) || !fn_get_payload_ ||
        !fn_free_str_) {
      return out;
    }

    char* raw_json = fn_get_payload_(page_url.c_str());
    if (!raw_json) {
      return out;
    }
    std::string json_str(raw_json);
    fn_free_str_(raw_json);

    std::optional<base::Value> parsed =
        base::JSONReader::Read(json_str, base::JSON_PARSE_CHROMIUM_EXTENSIONS);
    if (parsed.has_value() && parsed->is_dict()) {
      const base::DictValue& dict = parsed->GetDict();
      if (const std::string* css = dict.FindString("css")) {
        out.css = *css;
      }
      if (const std::string* script = dict.FindString("script")) {
        out.script = *script;
      }
    }

    // Cache the successfully computed result
    {
      base::AutoLock lock(cache_lock_);
      payload_cache_.Put(cache_key, out);
    }

    return out;
  }

  ShieldStatsSnapshot GetStats() const {
    if (!ready_.load(std::memory_order_acquire) || !fn_get_stats_) {
      return ShieldStatsSnapshot{};
    }
    auto stats = fn_get_stats_();
    stats.ads_blocked += baseline_.ads_blocked;
    stats.trackers_blocked += baseline_.trackers_blocked;
    stats.bytes_saved += baseline_.bytes_saved;
    stats.ms_saved += baseline_.ms_saved;
    stats.fp_normalized += baseline_.fp_normalized;
    stats.clipboard_blocked += baseline_.clipboard_blocked;
    stats.safepay_passed += baseline_.safepay_passed;
    stats.neutralized_ads += g_neutralized_ads.load(std::memory_order_relaxed);
    return stats;
  }

  bool SetLevel(int32_t level) {
    if (!ready_.load(std::memory_order_acquire) || !fn_set_level_ ||
        level < 0 || level > 3) {
      return false;
    }
    bool ok = fn_set_level_(level) == 0;
    if (ok) {
      level_ = level;
      Flush();
    }
    if (ok) {
      InvalidateCache();
    }
    return ok;
  }

  bool SetSafePay(bool enable) {
    if (!ready_.load(std::memory_order_acquire) || !fn_set_safepay_) {
      return false;
    }
    bool ok = fn_set_safepay_(enable) == 0;
    if (ok) {
      safepay_ = enable;
      Flush();
    }
    if (ok) {
      InvalidateCache();
    }
    return ok;
  }

  bool Allowed(const GURL& url) const {
    if (!has_domains_.load(std::memory_order_acquire)) {
      return false;
    }
    base::AutoLock lock(settings_lock_);
    for (const auto& domain : domains_) {
      if (url.DomainIs(domain)) {
        return true;
      }
    }
    return false;
  }

  bool ChangeDomain(const std::string& input, bool add) {
    if (!ready_.load(std::memory_order_acquire) || input.empty() ||
        input.find_first_of("/:@?#\\\\ \t\r\n") != std::string::npos) {
      return false;
    }
    GURL site("https://" + input);
    if (!site.is_valid() || !site.has_host()) {
      return false;
    }
    {
      base::AutoLock lock(settings_lock_);
      if (add) {
        domains_.insert(std::string(site.host()));
      } else if (!domains_.erase(std::string(site.host()))) {
        return false;
      }
      has_domains_.store(!domains_.empty(), std::memory_order_release);
    }
    InvalidateCache();
    Flush();
    return true;
  }

  std::vector<std::string> Domains() const {
    base::AutoLock lock(settings_lock_);
    return {domains_.begin(), domains_.end()};
  }

  int32_t Level() const { return level_.load(); }
  bool SafePay() const { return safepay_.load(); }

  void Flush() {
    if (!ready_.load(std::memory_order_acquire) || state_path_.empty()) {
      return;
    }
    writer_->PostTask(FROM_HERE, base::BindOnce(&RustShieldEngine::SaveState,
                                                base::Unretained(this)));
  }

  bool ReloadFiltersOnBackgroundThread() {
    if (!ready_.load(std::memory_order_acquire) || !fn_update_) {
      return false;
    }
    base::FilePath exe_dir;
    if (!base::PathService::Get(base::DIR_MODULE, &exe_dir)) {
      return false;
    }
    base::FilePath filter_path =
        exe_dir.Append(FILE_PATH_LITERAL("veloq_filters.txt"));
    std::string rules_text;
    if (!base::ReadFileToString(filter_path, &rules_text) ||
        rules_text.empty()) {
      return false;
    }
    bool ok = fn_update_(rules_text.c_str()) == 0;
    if (ok) {
      InvalidateCache();
      if (fn_load_resources_) {
        base::FilePath res_path =
            exe_dir.Append(FILE_PATH_LITERAL("veloq_resources.json"));
        std::string res_json;
        if (base::ReadFileToString(res_path, &res_json) && !res_json.empty()) {
          fn_load_resources_(res_json.c_str());
        }
      }
    }
    return ok;
  }

 private:
  void SaveState() {
    base::DictValue root;
    root.Set("level", Level());
    root.Set("safepay", SafePay());
    base::ListValue domains;
    for (const auto& domain : Domains()) {
      domains.Append(domain);
    }
    root.Set("domains", std::move(domains));
    auto stats = GetStats();
    root.Set("ads_blocked", base::NumberToString(stats.ads_blocked));
    root.Set("trackers_blocked", base::NumberToString(stats.trackers_blocked));
    root.Set("bytes_saved", base::NumberToString(stats.bytes_saved));
    root.Set("ms_saved", base::NumberToString(stats.ms_saved));
    root.Set("fp_normalized", base::NumberToString(stats.fp_normalized));
    root.Set("clipboard_blocked",
             base::NumberToString(stats.clipboard_blocked));
    root.Set("safepay_passed", base::NumberToString(stats.safepay_passed));
    auto json = base::WriteJson(root);
    if (!json ||
        !base::ImportantFileWriter::WriteFileAtomically(state_path_, *json)) {
      LOG(ERROR) << "Could not save Veloq Shield state";
    }
  }

  void RestoreState() {
    base::FilePath dir;
    if (!base::PathService::Get(chrome::DIR_USER_DATA, &dir)) {
      return;
    }
    state_path_ = dir.AppendASCII("veloq_shield_state.json");
    std::string json;
    if (!base::ReadFileToString(state_path_, &json)) {
      return;
    }
    auto root =
        base::JSONReader::ReadDict(json, base::JSON_PARSE_CHROMIUM_EXTENSIONS);
    if (!root) {
      return;
    }
    int level = root->FindInt("level").value_or(1);
    if (fn_set_level_ && level >= 0 && level <= 3 &&
        fn_set_level_(level) == 0) {
      level_ = level;
    }
    bool safe = root->FindBool("safepay").value_or(false);
    if (fn_set_safepay_ && fn_set_safepay_(safe) == 0) {
      safepay_ = safe;
    }
    if (auto* list = root->FindList("domains")) {
      base::AutoLock lock(settings_lock_);
      for (const auto& d : *list) {
        if (d.is_string() && !d.GetString().empty()) {
          domains_.insert(d.GetString());
        }
      }
      has_domains_.store(!domains_.empty(), std::memory_order_release);
    }
    if (auto* v = root->FindString("ads_blocked")) {
      base::StringToUint64(*v, &baseline_.ads_blocked);
    }
    if (auto* v = root->FindString("trackers_blocked")) {
      base::StringToUint64(*v, &baseline_.trackers_blocked);
    }
    if (auto* v = root->FindString("bytes_saved")) {
      base::StringToUint64(*v, &baseline_.bytes_saved);
    }
    if (auto* v = root->FindString("ms_saved")) {
      base::StringToUint64(*v, &baseline_.ms_saved);
    }
    if (auto* v = root->FindString("fp_normalized")) {
      base::StringToUint64(*v, &baseline_.fp_normalized);
    }
    if (auto* v = root->FindString("clipboard_blocked")) {
      base::StringToUint64(*v, &baseline_.clipboard_blocked);
    }
    if (auto* v = root->FindString("safepay_passed")) {
      base::StringToUint64(*v, &baseline_.safepay_passed);
    }
  }

  void LoadOnBackgroundThread() {
    base::FilePath exe_dir;
    if (!base::PathService::Get(base::DIR_MODULE, &exe_dir)) {
      LOG(ERROR) << "[VeloqShield] Failed to resolve DIR_EXE.";
      return;
    }

    base::FilePath dll_path =
        exe_dir.Append(FILE_PATH_LITERAL("rust_shield.dll"));
    base::NativeLibraryLoadError load_error;
    library_ = base::LoadNativeLibrary(dll_path, &load_error);
    if (!library_) {
      LOG(ERROR) << "[VeloqShield] Failed to load rust_shield.dll: "
                 << load_error.ToString();
      return;
    }

    auto fn_init = reinterpret_cast<InitShieldEngineFn>(
        base::GetFunctionPointerFromNativeLibrary(library_,
                                                  "init_shield_engine"));
    fn_update_ = reinterpret_cast<UpdateFilterListsFn>(
        base::GetFunctionPointerFromNativeLibrary(library_,
                                                  "update_filter_lists"));
    fn_load_resources_ = reinterpret_cast<LoadResourcesJsonFn>(
        base::GetFunctionPointerFromNativeLibrary(library_,
                                                  "veloq_load_resources_json"));
    fn_should_block_ = reinterpret_cast<ShouldBlockRequestFn>(
        base::GetFunctionPointerFromNativeLibrary(library_,
                                                  "should_block_request"));
    fn_get_payload_ = reinterpret_cast<GetPageShieldPayloadFn>(
        base::GetFunctionPointerFromNativeLibrary(
            library_, "veloq_get_page_shield_payload"));
    fn_free_str_ = reinterpret_cast<FreeCStringFn>(
        base::GetFunctionPointerFromNativeLibrary(library_,
                                                  "veloq_free_c_string"));
    fn_get_stats_ = reinterpret_cast<GetLiveStatsFn>(
        base::GetFunctionPointerFromNativeLibrary(library_, "get_live_stats"));
    fn_set_level_ = reinterpret_cast<SetShieldLevelFn>(
        base::GetFunctionPointerFromNativeLibrary(library_,
                                                  "set_shield_level"));
    fn_set_safepay_ = reinterpret_cast<SetSafePayModeFn>(
        base::GetFunctionPointerFromNativeLibrary(library_,
                                                  "set_safepay_mode"));

    if (!fn_init || !fn_update_ || !fn_should_block_) {
      LOG(ERROR) << "[VeloqShield] Missing required FFI exports in "
                    "rust_shield.dll.";
      return;
    }

    int32_t init_rc = fn_init();
    if (init_rc != 0) {
      LOG(ERROR) << "[VeloqShield] init_shield_engine() failed: " << init_rc;
      return;
    }

    base::FilePath filter_path =
        exe_dir.Append(FILE_PATH_LITERAL("veloq_filters.txt"));
    std::string rules_text;
    if (base::ReadFileToString(filter_path, &rules_text) &&
        !rules_text.empty()) {
      fn_update_(rules_text.c_str());
    }

    if (fn_load_resources_) {
      base::FilePath res_path =
          exe_dir.Append(FILE_PATH_LITERAL("veloq_resources.json"));
      std::string res_json;
      if (base::ReadFileToString(res_path, &res_json) && !res_json.empty()) {
        int32_t res_rc = fn_load_resources_(res_json.c_str());
        LOG(INFO) << "[VeloqShield] Loaded veloq_resources.json ("
                  << res_json.size() << " bytes, rc=" << res_rc << ").";
      }
    }

    RestoreState();
    ready_.store(true, std::memory_order_release);
    InvalidateCache();
  }

  base::NativeLibrary library_ = nullptr;
  UpdateFilterListsFn fn_update_ = nullptr;
  LoadResourcesJsonFn fn_load_resources_ = nullptr;
  ShouldBlockRequestFn fn_should_block_ = nullptr;
  GetPageShieldPayloadFn fn_get_payload_ = nullptr;
  FreeCStringFn fn_free_str_ = nullptr;
  GetLiveStatsFn fn_get_stats_ = nullptr;
  SetShieldLevelFn fn_set_level_ = nullptr;
  SetSafePayModeFn fn_set_safepay_ = nullptr;
  mutable base::Lock settings_lock_;
  std::set<std::string> domains_ GUARDED_BY(settings_lock_);
  std::atomic<bool> has_domains_{false};
  std::atomic<int32_t> level_{1};
  std::atomic<bool> safepay_{false};
  base::FilePath state_path_;
  ShieldStatsSnapshot baseline_;
  scoped_refptr<base::SequencedTaskRunner> writer_ =
      base::ThreadPool::CreateSequencedTaskRunner(
          {base::MayBlock(), base::TaskShutdownBehavior::BLOCK_SHUTDOWN});
  std::atomic<bool> init_started_{false};
  std::atomic<bool> ready_{false};

  mutable base::Lock cache_lock_;
  base::LRUCache<std::pair<std::string, bool>, PageShieldRules> payload_cache_{
      256};
};

const char* DestinationToAdblockType(
    network::mojom::RequestDestination destination) {
  switch (destination) {
    case network::mojom::RequestDestination::kScript:
    case network::mojom::RequestDestination::kWorker:
    case network::mojom::RequestDestination::kSharedWorker:
    case network::mojom::RequestDestination::kServiceWorker:
      return "script";
    case network::mojom::RequestDestination::kImage:
      return "image";
    case network::mojom::RequestDestination::kStyle:
      return "stylesheet";
    case network::mojom::RequestDestination::kIframe:
    case network::mojom::RequestDestination::kFrame:
    case network::mojom::RequestDestination::kFencedframe:
      return "sub_frame";
    case network::mojom::RequestDestination::kFont:
      return "font";
    case network::mojom::RequestDestination::kAudio:
    case network::mojom::RequestDestination::kVideo:
    case network::mojom::RequestDestination::kTrack:
      return "media";
    case network::mojom::RequestDestination::kEmpty:
      return "xmlhttprequest";
    case network::mojom::RequestDestination::kDocument:
      return "main_frame";
    default:
      return "other";
  }
}

class VeloqShieldURLLoaderFactory
    : public network::SelfDeletingURLLoaderFactory {
 public:
  VeloqShieldURLLoaderFactory(
      std::string default_source_url,
      mojo::PendingReceiver<network::mojom::URLLoaderFactory> factory_receiver,
      mojo::PendingRemote<network::mojom::URLLoaderFactory> target_factory,
      base::SelfDeletingPassKey key)
      : network::SelfDeletingURLLoaderFactory(std::move(factory_receiver), key),
        default_source_url_(std::move(default_source_url)) {
    target_factory_.Bind(std::move(target_factory));
    target_factory_.set_disconnect_handler(
        base::BindOnce(&VeloqShieldURLLoaderFactory::OnTargetFactoryError,
                       base::Unretained(this)));
  }

  void CreateLoaderAndStart(
      mojo::PendingReceiver<network::mojom::URLLoader> loader_receiver,
      int32_t request_id,
      uint32_t options,
      const network::ResourceRequest& request,
      mojo::PendingRemote<network::mojom::URLLoaderClient> client,
      const net::MutableNetworkTrafficAnnotationTag& traffic_annotation)
      override {
    // O(1) Internal Scheme & Non-HTTP/HTTPS Fast-Path: pass through directly
    if (!request.url.SchemeIsHTTPOrHTTPS() ||
        IsInternalOrNonWebScheme(request.url.spec())) {
      target_factory_->CreateLoaderAndStart(
          std::move(loader_receiver), request_id, options, request,
          std::move(client), traffic_annotation);
      return;
    }

    if (request.destination != network::mojom::RequestDestination::kDocument) {
      std::string source_url = default_source_url_;
      if (source_url.empty() && request.request_initiator.has_value() &&
          !request.request_initiator->opaque()) {
        source_url = request.request_initiator->GetURL().spec();
      }
      if (source_url.empty() && request.referrer.is_valid()) {
        source_url = request.referrer.spec();
      }

      const char* res_type = DestinationToAdblockType(request.destination);
      if (RustShieldEngine::GetInstance().ShouldBlockFast(request.url,
                                                          source_url, res_type)) {
        mojo::Remote<network::mojom::URLLoaderClient> client_remote(
            std::move(client));
        client_remote->OnComplete(
            network::URLLoaderCompletionStatus(net::ERR_BLOCKED_BY_CLIENT));
        return;
      }
    }

    target_factory_->CreateLoaderAndStart(
        std::move(loader_receiver), request_id, options, request,
        std::move(client), traffic_annotation);
  }

 private:
  ~VeloqShieldURLLoaderFactory() override = default;

  void OnTargetFactoryError() { DisconnectReceiversAndDestroy(); }

  std::string default_source_url_;
  mojo::Remote<network::mojom::URLLoaderFactory> target_factory_;
};

}  // namespace

void AttachShieldInterceptor(
    const net::IsolationInfo& isolation_info,
    const url::Origin& request_initiator,
    network::URLLoaderFactoryBuilder& factory_builder) {
  // O(1) Fast-Path: immediate short-circuit for internal browser schemes
  const std::string& scheme = request_initiator.scheme();
  if (scheme == "chrome" || scheme == "chrome-untrusted" ||
      scheme == "devtools" || scheme == "veloq" ||
      scheme == "chrome-extension" || scheme == "data" || scheme == "blob" ||
      scheme == "about" || scheme == "file") {
    return;
  }

  RustShieldEngine::GetInstance().EnsureInitialized();

  std::string source_url;
  if (isolation_info.top_frame_origin().has_value() &&
      !isolation_info.top_frame_origin()->opaque()) {
    source_url = isolation_info.top_frame_origin()->GetURL().spec();
  } else if (!request_initiator.opaque()) {
    source_url = request_initiator.GetURL().spec();
  }

  auto [pending_receiver, pending_remote] = factory_builder.Append();
  base::MakeSelfDeleting<VeloqShieldURLLoaderFactory>(
      std::move(source_url), std::move(pending_receiver),
      std::move(pending_remote));
}

PageShieldRules GetPageShieldRulesForUrl(const std::string& page_url,
                                         bool is_main_frame) {
  // O(1) Fast-Path: return empty rules immediately with zero lock/FFI
  if (page_url.empty() || IsInternalOrNonWebScheme(page_url)) {
    return PageShieldRules{};
  }
  RustShieldEngine::GetInstance().EnsureInitialized();
  return RustShieldEngine::GetInstance().GetPayloadForUrl(page_url,
                                                          is_main_frame);
}

ShieldStatsSnapshot GetLiveShieldStats() {
  RustShieldEngine::GetInstance().EnsureInitialized();
  return RustShieldEngine::GetInstance().GetStats();
}

bool SetShieldLevel(int32_t level) {
  RustShieldEngine::GetInstance().EnsureInitialized();
  return RustShieldEngine::GetInstance().SetLevel(level);
}

bool SetSafePayMode(bool enable) {
  RustShieldEngine::GetInstance().EnsureInitialized();
  return RustShieldEngine::GetInstance().SetSafePay(enable);
}

bool WhitelistDomain(const std::string& domain) {
  RustShieldEngine::GetInstance().EnsureInitialized();
  return RustShieldEngine::GetInstance().ChangeDomain(domain, true);
}

bool RemoveWhitelistedDomain(const std::string& domain) {
  return RustShieldEngine::GetInstance().ChangeDomain(domain, false);
}
std::vector<std::string> GetWhitelistedDomains() {
  return RustShieldEngine::GetInstance().Domains();
}
int32_t GetShieldLevel() {
  return RustShieldEngine::GetInstance().Level();
}
bool IsSafePayEnabled() {
  return RustShieldEngine::GetInstance().SafePay();
}
void FlushShieldState() {
  RustShieldEngine::GetInstance().Flush();
}

bool ReloadFilterLists() {
  RustShieldEngine::GetInstance().EnsureInitialized();
  return RustShieldEngine::GetInstance().ReloadFiltersOnBackgroundThread();
}

void InvalidateShieldCache() {
  RustShieldEngine::GetInstance().InvalidateCache();
}


void IncrementNeutralizedAds(int32_t count) {
  if (count > 0) {
    g_neutralized_ads.fetch_add(static_cast<uint64_t>(count),
                                std::memory_order_relaxed);
  }
}

}  // namespace veloq
