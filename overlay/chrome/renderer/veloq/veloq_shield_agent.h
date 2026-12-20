#ifndef CHROME_RENDERER_VELOQ_VELOQ_SHIELD_AGENT_H_
#define CHROME_RENDERER_VELOQ_VELOQ_SHIELD_AGENT_H_

#include <cstdint>

#include "base/memory/weak_ptr.h"
#include "chrome/common/veloq/veloq_shield.mojom.h"
#include "content/public/renderer/render_frame_observer.h"
#include "mojo/public/cpp/bindings/remote.h"
#include "third_party/blink/public/web/web_document_loader.h"
#include "url/gurl.h"
#include "v8/include/v8-forward.h"

namespace veloq {

class VeloqShieldAgent : public content::RenderFrameObserver {
 public:
  explicit VeloqShieldAgent(content::RenderFrame* render_frame);
  VeloqShieldAgent(const VeloqShieldAgent&) = delete;
  VeloqShieldAgent& operator=(const VeloqShieldAgent&) = delete;
  ~VeloqShieldAgent() override;

  // content::RenderFrameObserver:
  void DidCreateScriptContext(v8::Local<v8::Context> context,
                              int32_t world_id) override;
  void ReadyToCommitNavigation(
      blink::WebDocumentLoader* document_loader) override;
  void OnDestruct() override;

 private:
  void OnPageShieldPayload(const GURL& expected_url,
                           mojom::PageShieldPayloadPtr payload);

  mojo::Remote<mojom::ShieldFrameHost> shield_host_;
  base::WeakPtrFactory<VeloqShieldAgent> weak_factory_{this};
};

}  // namespace veloq

#endif  // CHROME_RENDERER_VELOQ_VELOQ_SHIELD_AGENT_H_
