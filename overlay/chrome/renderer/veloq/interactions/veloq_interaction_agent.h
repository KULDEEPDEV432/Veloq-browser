#ifndef CHROME_RENDERER_VELOQ_INTERACTIONS_VELOQ_INTERACTION_AGENT_H_
#define CHROME_RENDERER_VELOQ_INTERACTIONS_VELOQ_INTERACTION_AGENT_H_

#include "base/memory/weak_ptr.h"
#include "chrome/renderer/veloq/interactions/veloq_interactions.mojom.h"
#include "content/public/renderer/render_frame_observer.h"
#include "mojo/public/cpp/bindings/remote.h"
#include "third_party/blink/public/web/web_document_loader.h"
#include "url/gurl.h"
#include "v8/include/v8-forward.h"

namespace veloq {

class VeloqInteractionAgent : public content::RenderFrameObserver {
 public:
  explicit VeloqInteractionAgent(content::RenderFrame* render_frame);
  VeloqInteractionAgent(const VeloqInteractionAgent&) = delete;
  VeloqInteractionAgent& operator=(const VeloqInteractionAgent&) = delete;
  ~VeloqInteractionAgent() override;

  // content::RenderFrameObserver:
  void DidCreateScriptContext(v8::Local<v8::Context> context,
                              int32_t world_id) override;
  void DidCreateDocumentElement() override;
  void ReadyToCommitNavigation(
      blink::WebDocumentLoader* document_loader) override;
  void OnDestruct() override;

 private:
  void EnsureMojoConnection();
  void InjectAntiFlashIfGoogle(const GURL& url);
  void FetchConfigAndInjectScripts(const GURL& url);
  void InjectRuntimeScripts(const mojom::VeloqInteractionConfigPtr& config);
  void OnConfigReceived(mojom::VeloqInteractionConfigPtr config);
  void DispatchAction(const std::string& task, const std::string& text);

  mojo::Remote<mojom::VeloqInteractionHost> interaction_host_;
  bool scripts_injected_ = false;
  bool config_requested_ = false;
  base::WeakPtrFactory<VeloqInteractionAgent> weak_factory_{this};
};

}  // namespace veloq

#endif  // CHROME_RENDERER_VELOQ_INTERACTIONS_VELOQ_INTERACTION_AGENT_H_