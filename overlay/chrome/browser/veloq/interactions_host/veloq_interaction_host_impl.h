#ifndef CHROME_BROWSER_VELOQ_INTERACTIONS_HOST_VELOQ_INTERACTION_HOST_IMPL_H_
#define CHROME_BROWSER_VELOQ_INTERACTIONS_HOST_VELOQ_INTERACTION_HOST_IMPL_H_

#include <string>

#include "base/functional/callback.h"
#include "base/no_destructor.h"
#include "base/memory/self_deleting.h"
#include "base/memory/scoped_refptr.h"
#include "chrome/browser/veloq/interactions_host/veloq_interaction_config_store.h"
#include "chrome/renderer/veloq/interactions/veloq_interactions.mojom.h"
#include "content/public/browser/document_service.h"
#include "content/public/browser/web_contents.h"
#include "mojo/public/cpp/bindings/pending_receiver.h"

namespace veloq {

// Browser-side RenderFrameHost-scoped Mojo receiver for
// veloq::mojom::VeloqInteractionHost. Executes real Chromium browser actions
// (mouse gestures, clean copy, AI selection handoff, config) and is backed by
// a persistent profile-scoped VeloqInteractionConfigStore. Self-deletes when
// the Mojo pipe disconnects or the document/frame is torn down (no raw leaks).
class VeloqInteractionHostImpl
    : public content::DocumentService<veloq::mojom::VeloqInteractionHost> {
 public:
  static void Create(content::RenderFrameHost* render_frame_host,
                     mojo::PendingReceiver<veloq::mojom::VeloqInteractionHost>
                         receiver);

  VeloqInteractionHostImpl(const VeloqInteractionHostImpl&) = delete;
  VeloqInteractionHostImpl& operator=(const VeloqInteractionHostImpl&) = delete;

  // Sets the optional native AI Dock drawer callback used by SendSelectionToAi.
  // Called once during shell merge to open the AI Dock directly with the
  // selected text & task pre-loaded.
  using AiSelectionHandler = base::RepeatingCallback<void(
      content::WebContents* source, const std::string& task, const GURL& url)>;
  static AiSelectionHandler& GetAiSelectionHandler();
  static void SetAiSelectionHandler(const AiSelectionHandler& handler);

  // veloq::mojom::VeloqInteractionHost:
  void ExecuteGestureAction(const std::string& action) override;
  void SendSelectionToAi(const std::string& selected_text,
                         const std::string& task,
                         const std::string& page_url) override;
  void PeekLink(const std::string& url) override;
  void CopyCleanText(const std::string& plain_text) override;
  void RequestInteractionConfig(
      const std::string& origin,
      RequestInteractionConfigCallback callback) override;

  VeloqInteractionHostImpl(
      content::RenderFrameHost* render_frame_host,
      mojo::PendingReceiver<veloq::mojom::VeloqInteractionHost> receiver,
      base::SelfDeletingPassKey key);

 private:
  friend class base::SelfDeleting;
  ~VeloqInteractionHostImpl() override;

  content::WebContents* GetWebContents() const;

  scoped_refptr<VeloqInteractionConfigStore> config_store_;
  base::WeakPtrFactory<VeloqInteractionHostImpl> weak_factory_{this};

  static base::NoDestructor<AiSelectionHandler> g_ai_selection_handler_;
};

}  // namespace veloq

#endif  // CHROME_BROWSER_VELOQ_INTERACTIONS_HOST_VELOQ_INTERACTION_HOST_IMPL_H_
