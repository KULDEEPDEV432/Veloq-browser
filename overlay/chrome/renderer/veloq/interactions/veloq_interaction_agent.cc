#include "chrome/renderer/veloq/interactions/veloq_interaction_agent.h"

#include "base/json/json_writer.h"
#include "base/values.h"
#include "gin/function_template.h"
#include "gin/converter.h"
#include "third_party/blink/public/platform/scheduler/web_agent_group_scheduler.h"
#include "v8/include/v8.h"
#include "chrome/renderer/veloq/interactions/veloq_runtime_scripts.h"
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

VeloqInteractionAgent::VeloqInteractionAgent(content::RenderFrame* render_frame)
    : content::RenderFrameObserver(render_frame) {}

VeloqInteractionAgent::~VeloqInteractionAgent() = default;

void VeloqInteractionAgent::DidCreateScriptContext(
    v8::Local<v8::Context> context, int32_t world_id) {
  if (world_id == content::ISOLATED_WORLD_ID_CONTENT_END && render_frame()) {
    auto* isolate = render_frame()->GetWebFrame()->GetAgentGroupScheduler()->Isolate();
    v8::HandleScope scope(isolate);
    v8::Context::Scope context_scope(context);
    auto dispatch = gin::CreateFunctionTemplate(isolate, base::BindRepeating(
        &VeloqInteractionAgent::DispatchAction, weak_factory_.GetWeakPtr()));
    context->Global()->Set(context, gin::StringToSymbol(isolate, "veloqDispatch"),
                           dispatch->GetFunction(context).ToLocalChecked()).Check();
    return;
  }
  if (world_id != 0 || !render_frame() || !render_frame()->IsMainFrame()) {
    return;
  }

  blink::WebLocalFrame* frame = render_frame()->GetWebFrame();
  if (!frame || frame->GetDocument().IsNull()) {
    return;
  }

  GURL url(frame->GetDocument().Url());
  if (!url.SchemeIsHTTPOrHTTPS() && !url.SchemeIs("chrome-error")) {
    return;
  }


  InjectAntiFlashIfGoogle(url);
  if (!config_requested_) {
    config_requested_ = true;
    FetchConfigAndInjectScripts(url);
  }
}

void VeloqInteractionAgent::DidCreateDocumentElement() {
  if (!render_frame() || !render_frame()->IsMainFrame()) {
    return;
  }
  blink::WebLocalFrame* frame = render_frame()->GetWebFrame();
  if (!frame || frame->GetDocument().IsNull()) {
    return;
  }
  GURL url(frame->GetDocument().Url());
  if (!url.SchemeIsHTTPOrHTTPS() && !url.SchemeIs("chrome-error")) {
    return;
  }
  InjectAntiFlashIfGoogle(url);
  if (!config_requested_) {
    config_requested_ = true;
    FetchConfigAndInjectScripts(url);
  }
}

namespace {
bool g_last_veloq_is_dark = true;
}  // namespace

void VeloqInteractionAgent::InjectAntiFlashIfGoogle(const GURL& url) {
  if (!render_frame() || !render_frame()->IsMainFrame()) {
    return;
  }
  blink::WebLocalFrame* frame = render_frame()->GetWebFrame();
  if (!frame || frame->GetDocument().IsNull()) {
    return;
  }
  const std::string host(url.host());
  const std::string path(url.path());
  const bool is_google_host =
      host == "google.com" ||
      host.ends_with(".google.com") ||
      host.find(".google.") != std::string::npos ||
      host.starts_with("google.");
  if (!is_google_host) {
    return;
  }

  // Style Google /sorry verification cleanly as Veloq Security Check (Trusted-Types safe)
  if (path.starts_with("/sorry")) {
    static constexpr char kSorryCss[] = R"VELOQ_CSS(
      html, body {
        background: radial-gradient(circle at 50% 0%, #182036 0%, #0b0e14 68%) !important;
        background-color: #0b0e14 !important;
        color: #e6ebf5 !important;
        font-family: 'Segoe UI', system-ui, -apple-system, sans-serif !important;
        margin: 0 !important;
        min-height: 100vh !important;
      }
      hr, #infoDiv { display: none !important; }
      body > div:not(#veloq-verify-shell):not([style*="z-index"]):not([class*="g-recaptcha"]) {
        display: none !important;
      }
      #veloq-verify-shell {
        max-width: 440px !important;
        margin: 12vh auto 0 !important;
        padding: 30px 28px !important;
        background: rgba(20, 26, 40, 0.94) !important;
        border: 1px solid rgba(255, 255, 255, 0.12) !important;
        border-radius: 18px !important;
        box-shadow: 0 24px 64px rgba(0, 0, 0, 0.55) !important;
        text-align: center !important;
        display: block !important;
      }
      .veloq-v-badge {
        display: inline-block;
        font-size: 11px;
        font-weight: 600;
        letter-spacing: 0.08em;
        text-transform: uppercase;
        color: #8ab4f8;
        background: rgba(138, 180, 248, 0.14);
        border: 1px solid rgba(138, 180, 248, 0.30);
        border-radius: 999px;
        padding: 4px 12px;
        margin-bottom: 14px;
      }
      .veloq-v-title {
        font-size: 20px;
        font-weight: 600;
        color: #ffffff;
        margin: 0 0 8px 0;
      }
      .veloq-v-sub {
        font-size: 13.5px;
        line-height: 1.5;
        color: #a6b0c3;
        margin: 0 0 22px 0;
      }
      #captcha-form {
        display: flex !important;
        justify-content: center !important;
        margin: 0 !important;
      }
    )VELOQ_CSS";
    frame->GetDocument().InsertStyleSheet(blink::WebString::FromUtf8(kSorryCss));

    static constexpr char kSorryJs[] = R"VELOQ_JS(
(() => {
  if (window.__veloqSorryInit) return;
  window.__veloqSorryInit = true;
  const build = () => {
    const form = document.getElementById('captcha-form');
    if (!form || document.getElementById('veloq-verify-shell')) return;
    const shell = document.createElement('div');
    shell.id = 'veloq-verify-shell';

    const badge = document.createElement('div');
    badge.className = 'veloq-v-badge';
    badge.textContent = 'Veloq Shield';

    const title = document.createElement('div');
    title.className = 'veloq-v-title';
    title.textContent = 'Quick Security Check';

    const sub = document.createElement('div');
    sub.className = 'veloq-v-sub';
    sub.textContent = 'Your network requested a quick human check. Tick the box below to continue in Veloq Browser.';

    shell.appendChild(badge);
    shell.appendChild(title);
    shell.appendChild(sub);
    document.body.insertBefore(shell, document.body.firstChild);
    shell.appendChild(form);

    Array.from(document.body.children).forEach((el) => {
      if (el === shell) return;
      if (el.tagName === 'SCRIPT' || el.tagName === 'STYLE' || el.tagName === 'IFRAME') return;
      const st = el.getAttribute('style') || '';
      if (st.includes('z-index')) return;
      el.style.setProperty('display', 'none', 'important');
    });
    document.title = 'Security Check - Veloq Browser';
  };
  if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', build, { once: true });
  } else {
    build();
  }
  setTimeout(build, 120);
})();
)VELOQ_JS";
    frame->ExecuteScriptInIsolatedWorld(
        content::ISOLATED_WORLD_ID_CONTENT_END,
        blink::WebScriptSource(blink::WebString::FromUtf8(kSorryJs)),
        blink::BackForwardCacheAware::kAllow);
    return;
  }

  if (path.starts_with("/recaptcha")) {
    return;
  }

  if (path.starts_with("/url")) {
    const char* bg = g_last_veloq_is_dark ? "#0b0e14" : "#f4f6fa";
    std::string redir_css = "html,body{background:";
    redir_css += bg;
    redir_css += "!important;color:transparent!important}";
    frame->GetDocument().InsertStyleSheet(blink::WebString::FromUtf8(redir_css));
    return;
  }

  const bool is_search_path =
      path.empty() || path == "/" || path.starts_with("/search") ||
      path.starts_with("/webhp");
  if (!is_search_path) {
    return;
  }

  // Frame-0 native Blink stylesheet lock: physically prevents ANY raw Google UI flash
  // (even on slow connections) until kVeloqSearchSkinRuntime sets data-veloq-ready="1".
  const char* bg = g_last_veloq_is_dark ? "#090d16" : "#f2f6fd";
  std::string lock_css =
      "@keyframes veloqCurtainBar{0%{transform:translateX(-100%)}100%{transform:translateX(360%)}}"
      "html:not([data-veloq-ready=\"1\"]),html:not([data-veloq-ready=\"1\"]) body{"
      "background:";
  lock_css += bg;
  lock_css += "!important;background-color:";
  lock_css += bg;
  lock_css +=
      "!important}"
      "html:not([data-veloq-ready=\"1\"])::before{"
      "content:\"\";position:fixed;top:0;left:0;width:30%;height:3px;z-index:2147483647;"
      "background:linear-gradient(90deg,transparent,#60a5fa,#818cf8,transparent);"
      "animation:veloqCurtainBar 1.05s ease-in-out infinite;pointer-events:none}"
      "html:not([data-veloq-ready=\"1\"]) body{"
      "opacity:0!important;visibility:hidden!important}"
      "html[data-veloq-ready=\"1\"] body{transition:opacity .12s ease-out!important}"
      "#gbwa,a[aria-label*=\"Google apps\"],#footcnt,#fbar,.fbar,footer,[role=\"contentinfo\"],"
      ".c93Gbe,#SIvCob,iframe[name=\"callout\"],iframe[src*=\"og/promo\"],"
      "table.AaVjTc svg,table.AaVjTc span:empty,table.AaVjTc .SJajHc,"
      "table.AaVjTc .NVbCr,table.AaVjTc .csb{display:none!important}";
  frame->GetDocument().InsertStyleSheet(blink::WebString::FromUtf8(lock_css));

  // Failsafe reveal (6.5s so slow loads never expose raw Google UI early, yet never hang)
  static constexpr char kFailsafeReveal[] =
      "(() => {"
      "  if (window.__veloqRevealGuard) return;"
      "  window.__veloqRevealGuard = true;"
      "  setTimeout(() => {"
      "    if (document.documentElement) document.documentElement.setAttribute('data-veloq-ready', '1');"
      "  }, 6500);"
      "})();";
  frame->ExecuteScriptInIsolatedWorld(
      content::ISOLATED_WORLD_ID_CONTENT_END,
      blink::WebScriptSource(blink::WebString::FromUtf8(kFailsafeReveal)),
      blink::BackForwardCacheAware::kAllow);
}

void VeloqInteractionAgent::ReadyToCommitNavigation(
    blink::WebDocumentLoader* document_loader) {
  weak_factory_.InvalidateWeakPtrs();
  interaction_host_.reset();
  scripts_injected_ = false;
  config_requested_ = false;
}
void VeloqInteractionAgent::OnDestruct() {
  delete this;
}

void VeloqInteractionAgent::EnsureMojoConnection() {
  if (interaction_host_.is_bound()) {
    return;
  }
  render_frame()->GetBrowserInterfaceBroker().GetInterface(
      interaction_host_.BindNewPipeAndPassReceiver());
}

void VeloqInteractionAgent::DispatchAction(const std::string& task,
                                           const std::string& text) {
  if (task == "__sync_theme") {
    if (!render_frame()) {
      return;
    }
    EnsureMojoConnection();
    GURL url;
    if (blink::WebLocalFrame* frame = render_frame()->GetWebFrame();
        frame && !frame->GetDocument().IsNull()) {
      url = GURL(frame->GetDocument().Url());
    }
    interaction_host_->RequestInteractionConfig(
        url.spec(),
        base::BindOnce(
            [](base::WeakPtr<VeloqInteractionAgent> self,
               mojom::VeloqInteractionConfigPtr config) {
              if (!self || !config || !self->render_frame()) {
                return;
              }
              blink::WebLocalFrame* frame = self->render_frame()->GetWebFrame();
              if (!frame || frame->GetDocument().IsNull()) {
                return;
              }
              base::DictValue appearance;
              appearance.Set("theme", config->veloq_theme);
              appearance.Set("wallpaperMode", config->wallpaper_mode);
              appearance.Set("accent", config->wallpaper_accent);
              appearance.Set("isDark", config->wallpaper_is_dark);
              appearance.Set("wallpaperUrl", config->wallpaper_data_url);
              std::string js =
                  "if (window.__veloqApplyAppearance) window.__veloqApplyAppearance(" +
                  base::WriteJson(appearance).value_or("{}") + ");";
              frame->ExecuteScriptInIsolatedWorld(
                  content::ISOLATED_WORLD_ID_CONTENT_END,
                  blink::WebScriptSource(blink::WebString::FromUtf8(js)),
                  blink::BackForwardCacheAware::kAllow);
            },
            weak_factory_.GetWeakPtr()));
    return;
  }
  if (!interaction_host_.is_bound()) {
    return;
  }
  if (task == "peek") {
    interaction_host_->PeekLink(text);
  } else {
    interaction_host_->SendSelectionToAi(text, task, {});
  }
}

void VeloqInteractionAgent::FetchConfigAndInjectScripts(const GURL& url) {
  EnsureMojoConnection();

  interaction_host_->RequestInteractionConfig(
      url.spec(),
      base::BindOnce(&VeloqInteractionAgent::OnConfigReceived,
                     weak_factory_.GetWeakPtr()));
}

void VeloqInteractionAgent::OnConfigReceived(
    mojom::VeloqInteractionConfigPtr config) {
  if (!config) {
    return;
  }
  g_last_veloq_is_dark = config->wallpaper_is_dark;
  InjectRuntimeScripts(std::move(config));
}

void VeloqInteractionAgent::InjectRuntimeScripts(
    const mojom::VeloqInteractionConfigPtr& config) {
  if (scripts_injected_ || !render_frame()) {
    return;
  }

  blink::WebLocalFrame* frame = render_frame()->GetWebFrame();
  if (!frame || frame->GetDocument().IsNull()) {
    return;
  }

  const GURL page_url(frame->GetDocument().Url());
  if (page_url.SchemeIs("chrome-error")) {
    static constexpr char kVeloqNetErrorThemeRuntime[] = R"VELOQ_ERR(
(() => {
  if (window.__veloqNetErrorInit) return;
  window.__veloqNetErrorInit = true;

  function applyErrTheme(app) {
    if (!app) return;
    const raw = String(app.theme || '').toLowerCase();
    let t = 'obsidian';
    if (raw.includes('incognito')) t = 'incognito';
    else if (raw.includes('crystal')) t = 'crystal';
    else if (raw.includes('velvet')) t = 'velvet';
    else if (raw.includes('frost') || raw.includes('daylight') || raw.includes('light')) t = 'frost';
    else if (raw.includes('obsidian') || raw.includes('midnight') || raw.includes('dark')) t = 'obsidian';
    else t = app.isDark === false ? 'frost' : 'obsidian';

    const root = document.documentElement;
    root.setAttribute('data-veloq-theme', t);
    root.setAttribute('data-veloq-dark', app.isDark === false ? 'false' : 'true');
  }

  window.__veloqApplyAppearance = function(newApp) {
    window.__veloqAppearance = newApp;
    applyErrTheme(newApp);
  };

  function syncNow() {
    try {
      if (typeof window.veloqDispatch === 'function') {
        window.veloqDispatch('__sync_theme', '');
      }
    } catch {}
  }

  applyErrTheme(window.__veloqAppearance || {});
  window.addEventListener('focus', syncNow);
  document.addEventListener('visibilitychange', () => {
    if (document.visibilityState === 'visible') syncNow();
  });
})();
)VELOQ_ERR";

    base::DictValue appearance;
    appearance.Set("theme", config->veloq_theme);
    appearance.Set("wallpaperMode", config->wallpaper_mode);
    appearance.Set("accent", config->wallpaper_accent);
    appearance.Set("isDark", config->wallpaper_is_dark);
    appearance.Set("wallpaperUrl", "");
    std::string err_script =
        "window.__veloqAppearance = " +
        base::WriteJson(appearance).value_or("{}") + ";\n" +
        kVeloqNetErrorThemeRuntime;
    frame->ExecuteScriptInIsolatedWorld(
        content::ISOLATED_WORLD_ID_CONTENT_END,
        blink::WebScriptSource(blink::WebString::FromUtf8(err_script)),
        blink::BackForwardCacheAware::kAllow);
    scripts_injected_ = true;
    return;
  }

  std::string combined_script;

  if (config->gestures_enabled) {
    combined_script += kMouseGesturesRuntime;
    combined_script += "\n";
  }
  if (config->selection_pill_enabled) {
    combined_script += kSelectionPillRuntime;
    combined_script += "\n";
  }
  if (config->hover_preconnect_enabled) {
    combined_script += kHoverPreconnectRuntime;
    combined_script += "\n";
  }
  if (config->smart_dark_enabled) {
    combined_script += kSmartDarkModeRuntime;
    combined_script += "\n";
  }
  const std::string page_host(page_url.host());
  const std::string page_path(page_url.path());
  const bool is_google_search_surface =
      (page_host == "google.com" || page_host.ends_with(".google.com") ||
       page_host.find(".google.") != std::string::npos ||
       page_host.starts_with("google.")) &&
      (page_path.empty() || page_path == "/" ||
       page_path.starts_with("/search") || page_path.starts_with("/webhp"));
  if (is_google_search_surface) {
    // Immediately align the Frame-0 loading curtain with the exact active Veloq theme
    const std::string& th = config->veloq_theme;
    const char* curtain_bg = config->wallpaper_is_dark ? "#090d16" : "#f2f6fd";
    if (th == "incognito") {
      curtain_bg = "#0b0914";
    } else if (th == "velvet") {
      curtain_bg = "#efe7fc";
    } else if (th == "frost") {
      curtain_bg = "#f2f6fd";
    } else if (th == "obsidian" || th == "onyx") {
      curtain_bg = "#070a11";
    }
    std::string theme_curtain_css =
        "html:not([data-veloq-ready=\"1\"]),html:not([data-veloq-ready=\"1\"]) body{"
        "background:";
    theme_curtain_css += curtain_bg;
    theme_curtain_css += "!important;background-color:";
    theme_curtain_css += curtain_bg;
    theme_curtain_css += "!important}";
    frame->GetDocument().InsertStyleSheet(
        blink::WebString::FromUtf8(theme_curtain_css));

    base::DictValue appearance;
    appearance.Set("theme", config->veloq_theme);
    appearance.Set("wallpaperMode", config->wallpaper_mode);
    appearance.Set("accent", config->wallpaper_accent);
    appearance.Set("isDark", config->wallpaper_is_dark);
    appearance.Set("wallpaperUrl", config->wallpaper_data_url);
    combined_script += "window.__veloqAppearance = " +
                       base::WriteJson(appearance).value_or("{}") + ";\n";
    combined_script += kVeloqSearchSkinRuntime;
    combined_script += "\n";
  }
  if (!config->slash_snippets.empty()) {
    combined_script += kSlashSnippetsRuntime;
    combined_script += "\n";
    base::DictValue snippets;
    for (const auto& [trigger, replacement] : config->slash_snippets) {
      snippets.Set(trigger, replacement);
    }
    combined_script += "window.veloqSlashSnippets.applyConfig({slash_snippets:" +
        base::WriteJson(snippets).value_or("{}") + "});";

  }

  if (!combined_script.empty()) {
    frame->ExecuteScriptInIsolatedWorld(
        content::ISOLATED_WORLD_ID_CONTENT_END,
        blink::WebScriptSource(blink::WebString::FromUtf8(combined_script)),
        blink::BackForwardCacheAware::kAllow);
  }

  scripts_injected_ = true;
}

}  // namespace veloq