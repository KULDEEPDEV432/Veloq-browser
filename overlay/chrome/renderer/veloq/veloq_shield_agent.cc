#include "base/functional/bind.h"
#include "chrome/renderer/veloq/veloq_shield_agent.h"

#include "base/strings/string_util.h"
#include "chrome/common/veloq/veloq_shield.mojom.h"
#include "content/public/common/isolated_world_ids.h"
#include "content/public/renderer/render_frame.h"
#include "third_party/blink/public/platform/browser_interface_broker_proxy.h"
#include "third_party/blink/public/platform/web_string.h"
#include "third_party/blink/public/platform/web_url.h"
#include "third_party/blink/public/web/web_document.h"
#include "third_party/blink/public/web/web_local_frame.h"
#include "third_party/blink/public/web/web_script_source.h"
#include "url/gurl.h"

namespace veloq {

namespace {

// Frame-0 native Blink CSS for YouTube: hides Sponsored cards, companion ads,
// banners, and overlays BEFORE first paint (zero flash).
inline constexpr char kYouTubeFrame0AdCss[] = R"VELOQ_YT_CSS(
  #masthead-ad,
  #player-ads,
  ytd-ad-slot-renderer,
  ytd-in-feed-ad-layout-renderer,
  ytd-promoted-sparkles-web-renderer,
  ytd-promoted-sparkles-text-search-renderer,
  ytd-display-ad-renderer,
  ytd-banner-promo-renderer,
  ytd-statement-banner-renderer,
  ytd-video-masthead-ad-v3-renderer,
  ytd-primetime-promo-renderer,
  ytd-companion-slot-renderer,
  ytd-action-companion-ad-renderer,
  ytd-compact-promoted-video-renderer,
  ytd-promoted-video-renderer,
  ytd-engagement-panel-section-list-renderer[target-id="engagement-panel-ads"],
  ytd-merch-shelf-renderer,
  ytd-mealbar-promo-renderer,
  ad-slot-renderer,
  ytw-ad-slot-renderer,
  .ytp-ad-overlay-container,
  .ytp-ad-message-container,
  .ytp-ad-text-overlay,
  .ytp-ad-image-overlay,
  ytd-rich-item-renderer:has(ytd-ad-slot-renderer, ytd-in-feed-ad-layout-renderer, ytd-display-ad-renderer, ad-slot-renderer),
  ytd-reel-video-renderer:has(ytd-ad-slot-renderer, ad-slot-renderer),
  ytd-item-section-renderer:has(> #contents > ytd-ad-slot-renderer:only-child),
  #secondary ytd-ad-slot-renderer,
  #related ytd-ad-slot-renderer,
  ytd-watch-next-secondary-results-renderer ytd-ad-slot-renderer,
  tp-yt-paper-dialog:has(ytd-enforcement-message-view-model) {
    display: none !important;
  }
)VELOQ_YT_CSS";

// Trusted-Types-safe Frame-0 YouTube ad pruner + Google Search ad neutralizer.
inline constexpr char kAdNeutralizerRuntime[] = R"VELOQ(
(() => {
  'use strict';
  const host = (location.hostname || '').toLowerCase();
  const isYT = host === 'youtube.com' || host.endsWith('.youtube.com');
  const isGoogle =
      host === 'google.com' || host.endsWith('.google.com') ||
      host === 'google.co.in' || host.endsWith('.google.co.in');
  if (!isYT && !isGoogle) return;
  if (isGoogle && (location.pathname.startsWith('/sorry') || location.pathname.startsWith('/recaptcha'))) return;
  if (window.__veloqAdNeutralized) return;
  window.__veloqAdNeutralized = true;

  // ---------------------------------------------------------------------------
  // 1) FRAME-0 YOUTUBE PLAYER AD-DATA PRUNER (Blocks pre-roll/mid-roll BEFORE
  //    YouTube player ever loads an ad segment -> zero black screen/buffering)
  // ---------------------------------------------------------------------------
  if (isYT && !window.__veloqYtPruneInstalled) {
    window.__veloqYtPruneInstalled = true;

    const stripPlayerObj = (obj) => {
      if (!obj || typeof obj !== 'object') return;
      if ('adPlacements' in obj) delete obj.adPlacements;
      if ('playerAds' in obj) delete obj.playerAds;
      if ('adSlots' in obj) delete obj.adSlots;
      if ('adBreakHeartbeatParams' in obj) delete obj.adBreakHeartbeatParams;
      if ('adBreakParams' in obj) delete obj.adBreakParams;
      try {
        if (obj.auxiliaryUi && obj.auxiliaryUi.messageRenderers &&
            obj.auxiliaryUi.messageRenderers.enforcementMessageViewModel) {
          delete obj.auxiliaryUi.messageRenderers.enforcementMessageViewModel;
        }
      } catch {}
    };

    const prunePayload = (val) => {
      if (!val || typeof val !== 'object') return val;
      if (Array.isArray(val)) {
        const limit = val.length < 8 ? val.length : 8;
        for (let i = 0; i < limit; i++) {
          const item = val[i];
          if (item && typeof item === 'object') {
            if ('adPlacements' in item || 'playerAds' in item || 'adSlots' in item) {
              stripPlayerObj(item);
            }
            if (item.playerResponse && typeof item.playerResponse === 'object') {
              stripPlayerObj(item.playerResponse);
            }
          }
        }
        return val;
      }
      if ('adPlacements' in val || 'playerAds' in val || 'adSlots' in val ||
          'adBreakHeartbeatParams' in val || 'auxiliaryUi' in val) {
        stripPlayerObj(val);
      }
      if (val.playerResponse && typeof val.playerResponse === 'object') {
        stripPlayerObj(val.playerResponse);
      }
      return val;
    };

    // Intercept initial ytInitialPlayerResponse assignment at Frame-0
    try {
      let ytPr = window.ytInitialPlayerResponse;
      if (ytPr && typeof ytPr === 'object') prunePayload(ytPr);
      Object.defineProperty(window, 'ytInitialPlayerResponse', {
        configurable: true,
        enumerable: true,
        get() { return ytPr; },
        set(v) {
          ytPr = (v && typeof v === 'object') ? prunePayload(v) : v;
        }
      });
    } catch {}

    // Intercept SPA /player JSON.parse calls (O(1) fast property check)
    try {
      const origParse = JSON.parse;
      JSON.parse = function() {
        const res = origParse.apply(this, arguments);
        return prunePayload(res);
      };
    } catch {}

    // Intercept fetch().then(r => r.json()) for /youtubei/v1/player & Shorts
    try {
      const origRespJson = Response.prototype.json;
      Response.prototype.json = function() {
        return origRespJson.apply(this, arguments).then((data) => prunePayload(data));
      };
    } catch {}
  }

  const hideEl = (el) => {
    if (!el || el.dataset.veloqHidden === '1') return;
    el.dataset.veloqHidden = '1';
    el.style.setProperty('display', 'none', 'important');
    el.hidden = true;
  };

  const hideSel = (sel) => {
    try {
      document.querySelectorAll(sel).forEach(hideEl);
    } catch {}
  };

  let veloqMutedForAd = false;
  let priorMutedState = false;
  let playerObs = null;
  let observedPlayer = null;

  function neutralizeYouTube() {
    hideSel(
        '#masthead-ad, #player-ads, ytd-ad-slot-renderer, ytd-in-feed-ad-layout-renderer, ' +
        'ytd-promoted-sparkles-web-renderer, ytd-promoted-sparkles-text-search-renderer, ' +
        'ytd-display-ad-renderer, .ytp-ad-overlay-container, .ytp-ad-message-container, ' +
        'ytd-banner-promo-renderer, ytd-statement-banner-renderer, ytd-video-masthead-ad-v3-renderer, ' +
        'ytd-companion-slot-renderer, ytd-action-companion-ad-renderer, ' +
        'ytd-compact-promoted-video-renderer, ytd-promoted-video-renderer, ' +
        'ytd-engagement-panel-section-list-renderer[target-id="engagement-panel-ads"], ' +
        'ad-slot-renderer, ytw-ad-slot-renderer');

    // Catch modern right-sidebar & feed Sponsored ViewModel cards safely
    try {
      const safeContainers = new Set([
        'secondary', 'secondary-inner', 'related', 'primary', 'primary-inner',
        'contents', 'page-manager', 'columns', 'content'
      ]);
      const adMarkers = document.querySelectorAll(
          'yt-ad-badge-view-model, ad-badge-view-model, feed-ad-metadata-view-model, ' +
          '#secondary badge-shape, #related badge-shape, #secondary [aria-label="Sponsored"], #related [aria-label="Sponsored"]');
      adMarkers.forEach((m) => {
        const tag = m.tagName.toLowerCase();
        if (tag === 'badge-shape') {
          const t = (m.textContent || '').trim().toLowerCase();
          if (t !== 'sponsored' && t !== 'ad') return;
        }
        const card = m.closest(
            'ytd-ad-slot-renderer, ytd-in-feed-ad-layout-renderer, ' +
            'ytd-promoted-sparkles-web-renderer, ytd-compact-promoted-video-renderer, ' +
            'ytd-engagement-panel-section-list-renderer, ytd-rich-item-renderer, ' +
            'ytd-video-renderer, yt-lockup-view-model, ad-slot-renderer');
        if (card && !safeContainers.has(card.id)) {
          hideEl(card);
        }
      });
    } catch {}

    const player = document.getElementById('movie_player');
    if (player && player !== observedPlayer) {
      observedPlayer = player;
      if (playerObs) {
        try { playerObs.disconnect(); } catch {}
      }
      playerObs = new MutationObserver(neutralizeYouTube);
      playerObs.observe(player, { attributes: true, attributeFilter: ['class'] });
    }

    const adActive = player && (
      player.classList.contains('ad-showing') ||
      player.classList.contains('ad-interrupting')
    );

    const videos = document.querySelectorAll('video');
    if (adActive) {
      videos.forEach((v) => {
        try {
          if (!veloqMutedForAd) {
            priorMutedState = !!v.muted;
            veloqMutedForAd = true;
          }
          v.muted = true;
        } catch {}
        try {
          if (isFinite(v.duration) && v.duration > 0) {
            v.currentTime = v.duration;
          } else {
            v.playbackRate = 16;
          }
        } catch {}
      });
      ['.ytp-ad-skip-button', '.ytp-skip-ad-button',
       '.ytp-ad-skip-button-modern', '.ytp-ad-skip-button-text',
       '.ytp-ad-skip-button-container button'].forEach((sel) => {
        document.querySelectorAll(sel).forEach((b) => {
          try { b.click(); } catch {}
        });
      });
    } else if (veloqMutedForAd) {
      veloqMutedForAd = false;
      videos.forEach((v) => {
        try { v.muted = priorMutedState; } catch {}
        try { if (v.playbackRate > 4) v.playbackRate = 1; } catch {}
      });
    }
  }

  function neutralizeGoogle() {
    hideSel(
        '#tads, #tadsb, #bottomads, #tvcap, [data-text-ad], [data-ta-slot], ' +
        '.uEierd, .commercial-unit-desktop-top, .GooglePromo, #ChromePromo, ' +
        '[aria-label*="Switch to Chrome"], [aria-label*="Get Chrome"]');

    const root = document.getElementById('center_col') ||
                 document.getElementById('main') ||
                 document.body;
    if (!root) return;
    const unsafeIds = new Set(['rso', 'search', 'center_col', 'main', 'rcnt', 'cnt']);
    root.querySelectorAll('span, div, h2, h3, h4').forEach((node) => {
      if (node.childElementCount > 1) return;
      const txt = (node.textContent || '').trim().toLowerCase();
      if (txt !== 'sponsored' &&
          txt !== 'sponsored result' &&
          txt !== 'sponsored results') {
        return;
      }
      let box = node.closest('[data-text-ad], .uEierd, #tads, #tadsb, #tvcap, #taw');
      if (!box) {
        let cur = node.parentElement;
        while (cur && cur !== document.body && !unsafeIds.has(cur.id)) {
          if (cur.querySelector('a[href]')) {
            box = cur;
            break;
          }
          cur = cur.parentElement;
        }
      }
      if (box && !unsafeIds.has(box.id)) {
        hideEl(box);
      }
    });
  }

  function injectVeloqGoogleSkin() {
    if (document.getElementById('veloq-google-skin')) return;
    const head = document.head || document.documentElement;
    if (!head) return;
    const style = document.createElement('style');
    style.id = 'veloq-google-skin';
    style.textContent = `
      #tads, #tadsb, #bottomads, #tvcap, [data-text-ad], [data-ta-slot],
      .uEierd, .commercial-unit-desktop-top, .GooglePromo, #ChromePromo {
        display: none !important;
      }
      .RNNXgb {
        border-radius: 12px !important;
        transition: border-color 140ms ease, box-shadow 140ms ease !important;
      }
      .RNNXgb:focus-within {
        border-color: #3b82f6 !important;
        box-shadow: 0 0 0 3px rgba(59, 130, 246, 0.22) !important;
      }
    `;
    head.appendChild(style);
  }

  const run = () => {
    if (isYT) neutralizeYouTube();
    if (isGoogle) {
      injectVeloqGoogleSkin();
      neutralizeGoogle();
    }
  };

  let scheduled = false;
  const scheduleRun = () => {
    if (scheduled) return;
    scheduled = true;
    setTimeout(() => {
      scheduled = false;
      run();
    }, 60);
  };

  const start = () => {
    run();
    const target = document.documentElement || document.body;
    if (target) {
      new MutationObserver(scheduleRun).observe(target, {
        childList: true,
        subtree: true,
      });
    }
    if (isYT) {
      setInterval(neutralizeYouTube, 250);
      window.addEventListener('yt-navigate-finish', run, { passive: true });
    }
  };

  if (document.documentElement) {
    start();
  } else {
    document.addEventListener('DOMContentLoaded', start, { once: true });
  }
})();
)VELOQ";

bool IsAdNeutralizationHost(const GURL& url) {
  std::string host(url.host());
  return host == "youtube.com" ||
         base::EndsWith(host, ".youtube.com",
                        base::CompareCase::INSENSITIVE_ASCII) ||
         host == "google.com" ||
         base::EndsWith(host, ".google.com",
                        base::CompareCase::INSENSITIVE_ASCII) ||
         host == "google.co.in" ||
         base::EndsWith(host, ".google.co.in",
                        base::CompareCase::INSENSITIVE_ASCII);
}

}  // namespace

VeloqShieldAgent::VeloqShieldAgent(content::RenderFrame* render_frame)
    : content::RenderFrameObserver(render_frame) {}

VeloqShieldAgent::~VeloqShieldAgent() = default;

namespace {

bool ShouldSkipShieldPayloadIpc(const GURL& url) {
  if (!url.is_valid()) return true;
  if (url.DomainIs("recaptcha.net") || url.DomainIs("gstatic.com") ||
      url.DomainIs("accounts.google.com") || url.DomainIs("apis.google.com") ||
      url.DomainIs("ogs.google.com") || url.DomainIs("googleusercontent.com") ||
      url.DomainIs("fonts.googleapis.com")) {
    return true;
  }
  const std::string host(url.host());
  if (host == "google.com" || host == "www.google.com" ||
      host == "google.co.in" || host == "www.google.co.in") {
    return true;
  }
  return false;
}

}  // namespace

void VeloqShieldAgent::DidCreateScriptContext(v8::Local<v8::Context> context,
                                              int32_t world_id) {
  if (world_id != 0 || !render_frame()) {
    return;
  }

  blink::WebLocalFrame* frame = render_frame()->GetWebFrame();
  if (!frame || frame->GetDocument().IsNull()) {
    return;
  }

  GURL url(frame->GetDocument().Url());
  if (!url.SchemeIsHTTPOrHTTPS()) {
    return;
  }

  const bool need_payload = !ShouldSkipShieldPayloadIpc(url);
  const bool need_neutralizer =
      render_frame()->IsMainFrame() && IsAdNeutralizationHost(url);

  if (!need_payload && !need_neutralizer) {
    return;
  }

  if (!shield_host_.is_bound()) {
    render_frame()->GetBrowserInterfaceBroker().GetInterface(
        shield_host_.BindNewPipeAndPassReceiver());
  }

  if (need_payload) {
    shield_host_->GetPageShieldPayload(
        url.spec(),
        base::BindOnce(&VeloqShieldAgent::OnPageShieldPayload,
                       weak_factory_.GetWeakPtr(), url));
  }

  if (need_neutralizer) {
    const std::string path(url.path());
    const bool is_captcha =
        path.starts_with("/sorry") || path.starts_with("/recaptcha");
    if (!is_captcha) {
      const std::string host(url.host());
      const bool is_yt =
          host == "youtube.com" ||
          base::EndsWith(host, ".youtube.com",
                         base::CompareCase::INSENSITIVE_ASCII);
      if (is_yt) {
        frame->GetDocument().InsertStyleSheet(
            blink::WebString::FromUtf8(kYouTubeFrame0AdCss));
        frame->ExecuteScript(blink::WebScriptSource(
            blink::WebString::FromUtf8(kAdNeutralizerRuntime)));
      } else {
        frame->ExecuteScriptInIsolatedWorld(
            content::ISOLATED_WORLD_ID_CONTENT_END,
            blink::WebScriptSource(
                blink::WebString::FromUtf8(kAdNeutralizerRuntime)),
            blink::BackForwardCacheAware::kAllow);
      }
      shield_host_->ReportNeutralizedAd();
    }
  }
}

void VeloqShieldAgent::ReadyToCommitNavigation(
    blink::WebDocumentLoader* document_loader) {
  weak_factory_.InvalidateWeakPtrs();
}

void VeloqShieldAgent::OnPageShieldPayload(const GURL& expected_url,
                                           mojom::PageShieldPayloadPtr payload) {
  if (!payload || !render_frame()) {
    return;
  }
  blink::WebLocalFrame* frame = render_frame()->GetWebFrame();
  if (!frame || frame->GetDocument().IsNull()) {
    return;
  }
  if (GURL(frame->GetDocument().Url()) != expected_url) {
    return;
  }
  if (!payload->css.empty()) {
    frame->GetDocument().InsertStyleSheet(
        blink::WebString::FromUtf8(payload->css));
  }
  if (!payload->script.empty()) {
    frame->ExecuteScript(
        blink::WebScriptSource(blink::WebString::FromUtf8(payload->script)));
  }
}

void VeloqShieldAgent::OnDestruct() {
  delete this;
}

}  // namespace veloq
