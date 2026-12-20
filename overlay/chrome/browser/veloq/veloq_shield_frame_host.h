#ifndef CHROME_BROWSER_VELOQ_VELOQ_SHIELD_FRAME_HOST_H_
#define CHROME_BROWSER_VELOQ_VELOQ_SHIELD_FRAME_HOST_H_

#include "chrome/common/veloq/veloq_shield.mojom.h"
#include "mojo/public/cpp/bindings/pending_receiver.h"

namespace content {
class RenderFrameHost;
}  // namespace content

namespace veloq {

void BindShieldFrameHost(
    content::RenderFrameHost* frame_host,
    mojo::PendingReceiver<mojom::ShieldFrameHost> receiver);

}  // namespace veloq

#endif  // CHROME_BROWSER_VELOQ_VELOQ_SHIELD_FRAME_HOST_H_