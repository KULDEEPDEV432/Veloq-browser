#include "chrome/browser/veloq/veloq_shield_frame_host.h"

#include <string>
#include <utility>

#include "base/functional/bind.h"
#include "base/task/task_traits.h"
#include "base/task/thread_pool.h"
#include "chrome/browser/veloq/veloq_shield_bridge.h"
#include "content/public/browser/render_frame_host.h"
#include "mojo/public/cpp/bindings/self_owned_receiver.h"

namespace veloq {
namespace {

class ShieldFrameHostImpl : public mojom::ShieldFrameHost {
 public:
  ShieldFrameHostImpl() = default;
  ~ShieldFrameHostImpl() override = default;

  void GetPageShieldPayload(const std::string& page_url,
                            GetPageShieldPayloadCallback callback) override {
    base::ThreadPool::PostTaskAndReplyWithResult(
        FROM_HERE, base::TaskTraits(base::TaskPriority::USER_VISIBLE),
        base::BindOnce(
            [](std::string url) { return GetPageShieldRulesForUrl(url); },
            page_url),
        base::BindOnce(
            [](GetPageShieldPayloadCallback cb, PageShieldRules rules) {
              auto payload = mojom::PageShieldPayload::New();
              payload->css = std::move(rules.css);
              payload->script = std::move(rules.script);
              std::move(cb).Run(std::move(payload));
            },
            std::move(callback)));
  }

  void ReportNeutralizedAd() override {
    veloq::IncrementNeutralizedAds(1);
  }
};

}  // namespace

void BindShieldFrameHost(
    content::RenderFrameHost* frame_host,
    mojo::PendingReceiver<mojom::ShieldFrameHost> receiver) {
  if (!frame_host) {
    return;
  }
  mojo::MakeSelfOwnedReceiver(std::make_unique<ShieldFrameHostImpl>(),
                              std::move(receiver));
}

}  // namespace veloq