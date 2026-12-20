#ifndef CHROME_RENDERER_VELOQ_INTERACTIONS_VELOQ_RUNTIME_SCRIPTS_H_
#define CHROME_RENDERER_VELOQ_INTERACTIONS_VELOQ_RUNTIME_SCRIPTS_H_

namespace veloq {

inline constexpr char kMouseGesturesRuntime[] = R"VELOQ(
(() => {
  'use strict';

  const MOVEMENT_THRESHOLD = 28;
  const COLORS = {
    trail: '#1e6fff',
    badgeBg: '#1e2a4a',
    badgeFg: '#e8efff',
    badgeBorder: '#3a5ba0'
  };

  let isRightButtonDown = false;
  let startX = 0;
  let startY = 0;
  let currentX = 0;
  let currentY = 0;
  let hasCrossedThreshold = false;
  let canvas = null;
  let ctx = null;
  let animationId = null;
  let points = [];
  let badgeEl = null;
  let shadowHost = null;
  let shadowRoot = null;
  let suppressedContextMenu = false;

  function createShadowHost() {
    shadowHost = document.createElement('div');
    shadowHost.style.cssText = `
      position: fixed;
      top: 0;
      left: 0;
      width: 100vw;
      height: 100vh;
      pointer-events: none;
      z-index: 2147483647;
    `;
    shadowRoot = shadowHost.attachShadow({ mode: 'closed' });
    document.documentElement.appendChild(shadowHost);
  }

  function createCanvas() {
    canvas = document.createElement('canvas');
    canvas.width = window.innerWidth;
    canvas.height = window.innerHeight;
    canvas.style.cssText = 'position: fixed; top: 0; left: 0; pointer-events: none;';
    ctx = canvas.getContext('2d');
    shadowRoot.appendChild(canvas);
  }

  function createBadge() {
    badgeEl = document.createElement('div');
    badgeEl.style.cssText = `
      position: fixed;
      padding: 4px 10px;
      border-radius: 6px;
      font: 500 12px/1.2 system-ui, -apple-system, sans-serif;
      color: ${COLORS.badgeFg};
      background: ${COLORS.badgeBg};
      border: 1px solid ${COLORS.badgeBorder};
      box-shadow: 0 4px 16px rgba(0,0,0,0.35);
      pointer-events: none;
      opacity: 0;
      transform: translate(-50%, -50%) scale(0.9);
      transition: opacity 120ms ease, transform 120ms ease;
      white-space: nowrap;
      z-index: 2147483647;
    `;
    shadowRoot.appendChild(badgeEl);
  }

  function getDirection(dx, dy) {
    const absX = Math.abs(dx);
    const absY = Math.abs(dy);
    if (absX > absY * 1.5) {
      return dx > 0 ? 'forward' : 'back';
    }
    if (absY > absX * 1.5) {
      return dy > 0 ? 'close_tab' : 'scroll_top';
    }
    if (absX > 10 && absY > 10) {
      return dx > 0 && dy > 0 ? 'new_tab' : 'none';
    }
    return 'none';
  }

  function getBadgeText(dir) {
    switch (dir) {
      case 'back': return '\u2190 Back';
      case 'forward': return '\u2192 Forward';
      case 'close_tab': return '\u2193\u2192 Close Tab';
      case 'scroll_top': return '\u2191 Top';
      case 'new_tab': return '\u2193 New Tab';
      default: return '';
    }
  }

  function updateBadge(dx, dy) {
    if (!badgeEl || !hasCrossedThreshold) return;
    const dir = getDirection(dx, dy);
    const text = getBadgeText(dir);
    if (!text) {
      badgeEl.style.opacity = '0';
      return;
    }
    badgeEl.textContent = text;
    badgeEl.style.left = `${currentX}px`;
    badgeEl.style.top = `${currentY - 36}px`;
    badgeEl.style.opacity = '1';
    badgeEl.style.transform = 'translate(-50%, -50%) scale(1)';
  }

  function drawTrail() {
    if (!ctx || points.length < 2) return;
    ctx.clearRect(0, 0, canvas.width, canvas.height);
    ctx.strokeStyle = COLORS.trail;
    ctx.lineWidth = 3;
    ctx.lineCap = 'round';
    ctx.lineJoin = 'round';
    ctx.beginPath();
    ctx.moveTo(points[0].x, points[0].y);
    for (let i = 1; i < points.length; i++) {
      ctx.lineTo(points[i].x, points[i].y);
    }
    ctx.stroke();
  }

  function animate() {
    drawTrail();
    animationId = requestAnimationFrame(animate);
  }

  function startGesture(x, y) {
    isRightButtonDown = true;
    startX = x;
    startY = y;
    currentX = x;
    currentY = y;
    hasCrossedThreshold = false;
    points = [{ x, y }];
    createShadowHost();
    createCanvas();
    createBadge();
    animate();
  }

  function moveGesture(x, y) {
    if (!isRightButtonDown) return;
    currentX = x;
    currentY = y;
    points.push({ x, y });
    const dx = x - startX;
    const dy = y - startY;
    const dist = Math.hypot(dx, dy);
    if (!hasCrossedThreshold && dist >= MOVEMENT_THRESHOLD) {
      hasCrossedThreshold = true;
      suppressedContextMenu = true;
    }
    updateBadge(dx, dy);
  }

  function endGesture() {
    if (!isRightButtonDown) return;
    isRightButtonDown = false;
    if (animationId) {
      cancelAnimationFrame(animationId);
      animationId = null;
    }
    const dx = currentX - startX;
    const dy = currentY - startY;
    const dir = getDirection(dx, dy);
    if (hasCrossedThreshold && dir !== 'none') {
      const event = new CustomEvent('veloq-gesture', {
        detail: { action: dir },
        bubbles: true,
        composed: true
      });
      document.dispatchEvent(event);
    }
    cleanup();
  }

  function cleanup() {
    if (shadowHost) {
      shadowHost.remove();
      shadowHost = null;
      shadowRoot = null;
      canvas = null;
      ctx = null;
      badgeEl = null;
      points = [];
    }
  }

  function onPointerDown(e) {
    if (e.button === 2) {
      startGesture(e.clientX, e.clientY);
    }
  }

  function onPointerMove(e) {
    if (isRightButtonDown) {
      moveGesture(e.clientX, e.clientY);
    }
  }

  function onPointerUp(e) {
    if (e.button === 2) {
      endGesture();
    }
  }

  function onContextMenu(e) {
    if (suppressedContextMenu) {
      e.preventDefault();
      e.stopPropagation();
      suppressedContextMenu = false;
    }
  }

  function onBlur() {
    if (isRightButtonDown) {
      endGesture();
    }
  }

  function init() {
    document.addEventListener('pointerdown', onPointerDown, { passive: true });
    document.addEventListener('pointermove', onPointerMove, { passive: true });
    document.addEventListener('pointerup', onPointerUp, { passive: true });
    document.addEventListener('contextmenu', onContextMenu, true);
    window.addEventListener('blur', onBlur);
  }

  if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', init, { once: true });
  } else {
    init();
  }
})();
)VELOQ";

inline constexpr char kSelectionPillRuntime[] = R"VELOQ(
(() => {
  'use strict';

  const MIN_SELECTION_LENGTH = 3;
  const BUTTONS = [
    { id: 'copy', label: 'Copy', task: 'copy' },
    { id: 'ask', label: 'Ask AI', task: 'ask' },
    { id: 'explain', label: 'Explain', task: 'explain' }
  ];

  let pill = null;
  let shadowHost = null;
  let shadowRoot = null;
  let currentSelection = '';
  let currentRange = null;
  let hideTimeout = null;

  function createShadowHost() {
    shadowHost = document.createElement('div');
    shadowHost.style.cssText = `
      position: fixed;
      top: 0;
      left: 0;
      width: 100vw;
      height: 100vh;
      pointer-events: none;
      z-index: 2147483646;
    `;
    shadowRoot = shadowHost.attachShadow({ mode: 'closed' });
    document.documentElement.appendChild(shadowHost);
  }

  function createPill() {
    pill = document.createElement('div');
    pill.style.cssText = `
      position: fixed;
      display: flex;
      gap: 4px;
      padding: 6px;
      border-radius: 12px;
      background: rgba(20, 24, 36, 0.92);
      backdrop-filter: saturate(1.5) blur(16px);
      border: 1px solid rgba(100, 120, 160, 0.35);
      box-shadow: 0 8px 32px rgba(0,0,0,0.4), 0 0 0 1px rgba(255,255,255,0.05) inset;
      opacity: 0;
      transform: translate(-50%, 0) scale(0.92);
      transition: opacity 140ms cubic-bezier(0.2, 0, 0, 1),
                  transform 140ms cubic-bezier(0.2, 0, 0, 1);
      pointer-events: auto;
      z-index: 2147483646;
      font: 500 12px/1 system-ui, -apple-system, sans-serif;
      color: #e8efff;
    `;
    for (const btn of BUTTONS) {
      const button = document.createElement('button');
      button.type = 'button';
      button.dataset.task = btn.task;
      button.textContent = btn.label;
      button.style.cssText = `
        padding: 6px 12px;
        border: none;
        border-radius: 8px;
        background: transparent;
        color: inherit;
        font: inherit;
        cursor: pointer;
        transition: background 100ms ease;
        white-space: nowrap;
      `;
      button.addEventListener('mouseenter', () => {
        button.style.background = 'rgba(100, 120, 160, 0.25)';
      });
      button.addEventListener('mouseleave', () => {
        button.style.background = 'transparent';
      });
      button.addEventListener('pointerdown', (e) => {
        e.preventDefault();
        e.stopPropagation();
      });
      button.addEventListener('mousedown', (e) => {
        e.preventDefault();
        e.stopPropagation();
      });
      button.addEventListener('click', (e) => {
        if (!e.isTrusted) return;
        e.preventDefault();
        e.stopPropagation();
        handleButtonClick(btn.task);
      });
      pill.appendChild(button);
    }
    shadowRoot.appendChild(pill);
  }

  function isPasswordField(el) {
    if (!el) return false;
    if (el.tagName === 'INPUT') {
      const type = (el.type || '').toLowerCase();
      return type === 'password' || type === 'hidden';
    }
    return false;
  }

  function getSelectedText() {
    const sel = window.getSelection();
    if (!sel || sel.rangeCount === 0) return '';
    const text = sel.toString().trim();
    if (text.length < MIN_SELECTION_LENGTH) return '';
    const anchorNode = sel.anchorNode;
    if (anchorNode) {
      let el = anchorNode.nodeType === Node.TEXT_NODE ? anchorNode.parentElement : anchorNode;
      while (el) {
        if (isPasswordField(el) || el.isContentEditable) return '';
        if (el.tagName === 'TEXTAREA' || el.tagName === 'INPUT') return '';
        el = el.parentElement;
      }
    }
    return text;
  }

  function getSelectionRect() {
    const sel = window.getSelection();
    if (!sel || sel.rangeCount === 0) return null;
    const range = sel.getRangeAt(0);
    currentRange = range;
    return range.getBoundingClientRect();
  }

  function showPill() {
    const text = getSelectedText();
    if (!text) return;
    currentSelection = text;
    const rect = getSelectionRect();
    if (!rect) return;
    if (!shadowHost) createShadowHost();
    if (!pill) createPill();
    const x = Math.min(window.innerWidth - 110, Math.max(110, rect.left + rect.width / 2));
    const y = Math.max(48, rect.top - 10);
    pill.style.left = `${x}px`;
    pill.style.top = `${y}px`;
    pill.hidden = false;
    pill.style.display = 'flex';
    pill.style.opacity = '1';
    pill.style.transform = 'translate(-50%, -100%) scale(1)';
  }

  function hidePill(immediate = false) {
    if (!pill) return;
    if (hideTimeout) clearTimeout(hideTimeout);
    if (immediate) {
      pill.style.display = 'none';
      pill.style.opacity = '0';
      pill.style.transform = 'translate(-50%, 100%) scale(0.92)';
    } else {
      hideTimeout = setTimeout(() => {
        pill.style.display = 'none';
      pill.style.opacity = '0';
        pill.style.transform = 'translate(-50%, 100%) scale(0.92)';
      }, 120);
    }
  }

  async function handleButtonClick(task) {
    let text = currentSelection;
    if (!text) return;
    hidePill(true);
    if (task !== 'copy' && task !== 'copy_clean') {
      window.veloqDispatch(task, text.slice(0, 8000));
      return;
    }
    if (task === 'copy_clean') {
      try {
        const url = new URL(text);
        if (['https:', 'http:'].includes(url.protocol)) {
          for (const key of [...url.searchParams.keys()]) {
            if (/^(utm_.*|fbclid|gclid|si)$/i.test(key)) url.searchParams.delete(key);
          }
          text = url.href;
        }
      } catch {}
    }
    let copied = false;
    try {
      if (navigator.clipboard && navigator.clipboard.writeText) {
        await navigator.clipboard.writeText(text);
        copied = true;
      }
    } catch {}
    if (!copied) {
      const input = document.createElement('textarea');
      input.value = text;
      input.setAttribute('readonly', '');
      input.style.cssText = 'position:fixed;top:-9999px;left:-9999px;opacity:0;';
      (document.body || document.documentElement).appendChild(input);
      input.focus();
      input.select();
      try { copied = document.execCommand('copy'); } catch { copied = false; }
      input.remove();
    }
    const notice = document.createElement('div');
    notice.setAttribute('role', 'status');
    notice.textContent = copied ? 'Copied!' : 'Copy failed';
    notice.style.cssText = 'position:fixed;bottom:24px;left:50%;transform:translateX(-50%);padding:8px 16px;background:#172947;color:white;border-radius:8px;z-index:2147483647;font:500 13px/1.2 system-ui,sans-serif;box-shadow:0 6px 20px rgba(0,0,0,0.35);';
    shadowRoot.append(notice);
    setTimeout(() => notice.remove(), 1200);
  }

  function onSelectionChange() {
    if (hideTimeout) clearTimeout(hideTimeout);
    const text = getSelectedText();
    if (text) {
      showPill();
    } else {
      hidePill();
    }
  }

  function onPointerDown(e) {
    if (e.target === shadowHost) return;
    if (pill && e.target !== pill && !pill.contains(e.target)) {
      hidePill();
    }
  }

  function onScroll() {
    hidePill();
  }

  function onKeyDown(e) {
    if (e.key === 'Escape') {
      hidePill(true);
    }
  }

  function init() {
    document.addEventListener('click', event => {
      const link = event.target.closest?.('a[href]');
      if (event.isTrusted && event.shiftKey && !event.ctrlKey && link &&
          ['https:', 'http:'].includes(link.protocol)) {
        event.preventDefault();
        window.veloqDispatch('peek', link.href);
      }
    }, true);
    document.addEventListener('selectionchange', onSelectionChange);
    document.addEventListener('pointerdown', onPointerDown, true);
    document.addEventListener('scroll', onScroll, { passive: true, capture: true });
    document.addEventListener('keydown', onKeyDown, true);
  }

  if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', init, { once: true });
  } else {
    init();
  }
})();
)VELOQ";

inline constexpr char kSlashSnippetsRuntime[] = R"VELOQ(
(() => {
  'use strict';

  const DEFAULT_SNIPPETS = {
    '/email': 'user@example.com',
    '/addr': '123 Main St, City, State 12345',
    '/bio': 'Software engineer passionate about building fast, reliable systems.',
    '/date': new Date().toLocaleDateString(),
    '/time': new Date().toLocaleTimeString(),
    '/lorem': 'Lorem ipsum dolor sit amet, consectetur adipiscing elit.'
  };

  let snippets = { ...DEFAULT_SNIPPETS };
  let pendingTrigger = '';
  let compositionActive = false;

  function isEditableTarget(el) {
    if (!el) return false;
    const tag = el.tagName.toLowerCase();
    if (tag === 'textarea') return true;
    if (tag === 'input') {
      const type = (el.type || 'text').toLowerCase();
      return ['text', 'email', 'search', 'url', 'tel'].includes(type);
    }
    return el.isContentEditable === true;
  }

  function getTextContent(el) {
    if (el.tagName === 'TEXTAREA' || el.tagName === 'INPUT') {
      return el.value;
    }
    return el.textContent || '';
  }

  function setTextContent(el, text) {
    if (el.tagName === 'TEXTAREA' || el.tagName === 'INPUT') {
      el.value = text;
    } else {
      const sel = window.getSelection();
      if (sel.rangeCount > 0) {
        const range = sel.getRangeAt(0);
        range.deleteContents();
        range.insertNode(document.createTextNode(text));
        range.collapse(false);
        sel.removeAllRanges();
        sel.addRange(range);
      }
    }
  }

  function getCursorPosition(el) {
    if (el.tagName === 'TEXTAREA' || el.tagName === 'INPUT') {
      return el.selectionStart;
    }
    const sel = window.getSelection();
    if (sel.rangeCount === 0) return 0;
    const range = sel.getRangeAt(0);
    const preCaretRange = range.cloneRange();
    preCaretRange.selectNodeContents(el);
    preCaretRange.setEnd(range.endContainer, range.endOffset);
    return preCaretRange.toString().length;
  }

  function setCursorPosition(el, pos) {
    if (el.tagName === 'TEXTAREA' || el.tagName === 'INPUT') {
      el.setSelectionRange(pos, pos);
      return;
    }
    const sel = window.getSelection();
    const range = document.createRange();
    let charIndex = 0;
    function traverse(node) {
      if (node.nodeType === Node.TEXT_NODE) {
        const nextCharIndex = charIndex + node.length;
        if (pos <= nextCharIndex) {
          range.setStart(node, pos - charIndex);
          range.collapse(true);
          sel.removeAllRanges();
          sel.addRange(range);
          return true;
        }
        charIndex = nextCharIndex;
      } else {
        for (const child of node.childNodes) {
          if (traverse(child)) return true;
        }
      }
      return false;
    }
    traverse(el);
  }

  function findAndReplaceTrigger(el, text, cursorPos) {
    for (const [trigger, replacement] of Object.entries(snippets)) {
      const triggerLen = trigger.length;
      if (cursorPos >= triggerLen) {
        const start = cursorPos - triggerLen;
        const beforeText = text.substring(start, cursorPos);
        if (beforeText === trigger) {
          const charBefore = start > 0 ? text[start - 1] : '';
          const isWordBoundary = start === 0 || /\s/.test(charBefore);
          if (isWordBoundary) {
            const newText = text.substring(0, start) + replacement + text.substring(cursorPos);
            const newCursorPos = start + replacement.length;
            return { newText, newCursorPos };
          }
        }
      }
    }
    return null;
  }

  function onInput(e) {
    if (compositionActive) return;
    const el = e.target;
    if (!isEditableTarget(el)) return;
    const text = getTextContent(el);
    const cursorPos = getCursorPosition(el);
    const result = findAndReplaceTrigger(el, text, cursorPos);
    if (result) {
      setTextContent(el, result.newText);
      setCursorPosition(el, result.newCursorPos);
      el.dispatchEvent(new Event('input', { bubbles: true, composed: true }));
    }
  }

  function onCompositionStart() {
    compositionActive = true;
  }

  function onCompositionEnd(e) {
    compositionActive = false;
    if (e.data) {
      onInput(e);
    }
  }

  function onKeyDown(e) {
    if (e.key === ' ' || e.key === 'Tab') {
      const el = e.target;
      if (!isEditableTarget(el)) return;
      const text = getTextContent(el);
      const cursorPos = getCursorPosition(el);
      const result = findAndReplaceTrigger(el, text, cursorPos);
      if (result) {
        e.preventDefault();
        setTextContent(el, result.newText);
        setCursorPosition(el, result.newCursorPos);
        el.dispatchEvent(new Event('input', { bubbles: true, composed: true }));
      }
    }
  }

  function applyConfig(config) {
    if (config && config.slash_snippets) {
      snippets = { ...DEFAULT_SNIPPETS, ...config.slash_snippets };
    }
  }

  function init() {
    document.addEventListener('input', onInput, true);
    document.addEventListener('compositionstart', onCompositionStart, true);
    document.addEventListener('compositionend', onCompositionEnd, true);
    document.addEventListener('keydown', onKeyDown, true);
    window.addEventListener('veloq-config-update', (e) => {
      if (e.detail && e.detail.slash_snippets) {
        applyConfig(e.detail);
      }
    });
  }

  if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', init, { once: true });
  } else {
    init();
  }

  window.veloqSlashSnippets = { applyConfig };
})();
)VELOQ";

inline constexpr char kHoverPreconnectRuntime[] = R"VELOQ(
(() => {
  'use strict';

  const HOVER_DELAY = 65;
  const MAX_ORIGINS = 12;

  let hoverTimer = null;
  let currentLink = null;
  let preconnectedOrigins = new Set();

  function getOrigin(url) {
    try {
      const u = new URL(url, window.location.href);
      return u.origin;
    } catch {
      return null;
    }
  }

  function isValidLink(el) {
    if (el.tagName !== 'A') return false;
    const href = el.getAttribute('href');
    if (!href) return false;
    return href.startsWith('https://');
  }

  function preconnectOrigin(origin) {
    if (preconnectedOrigins.has(origin)) return;
    if (preconnectedOrigins.size >= MAX_ORIGINS) return;
    preconnectedOrigins.add(origin);
    const preconnect = document.createElement('link');
    preconnect.rel = 'preconnect';
    preconnect.href = origin;
    preconnect.crossOrigin = 'anonymous';
    const dnsPrefetch = document.createElement('link');
    dnsPrefetch.rel = 'dns-prefetch';
    dnsPrefetch.href = origin;
    document.head.appendChild(preconnect);
    document.head.appendChild(dnsPrefetch);
  }

  function onPointerOver(e) {
    const link = e.target.closest('a[href^="https://"]');
    if (!link || !isValidLink(link)) return;
    currentLink = link;
    hoverTimer = setTimeout(() => {
      const origin = getOrigin(link.href);
      if (origin) {
        preconnectOrigin(origin);
      }
      hoverTimer = null;
    }, HOVER_DELAY);
  }

  function onPointerOut(e) {
    if (hoverTimer) {
      clearTimeout(hoverTimer);
      hoverTimer = null;
    }
    currentLink = null;
  }

  function init() {
    document.addEventListener('pointerover', onPointerOver, { passive: true });
    document.addEventListener('pointerout', onPointerOut, { passive: true });
  }

  if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', init, { once: true });
  } else {
    init();
  }
})();
)VELOQ";

inline constexpr char kSmartDarkModeRuntime[] = R"VELOQ(
(() => {
  'use strict';

  const STYLE_ID = 'veloq-smart-dark';
  const DARK_CSS = `
    :root {
      --veloq-bg: #0d1117;
      --veloq-surface: #161b22;
      --veloq-surface-elevated: #1f2937;
      --veloq-border: #30363d;
      --veloq-text: #e6edf3;
      --veloq-text-muted: #8b949e;
      --veloq-link: #58a6ff;
      --veloq-accent: #1f6feb;
    }

    html, body {
      background-color: var(--veloq-bg) !important;
      color: var(--veloq-text) !important;
    }

    *:not(img):not(video):not(picture):not(canvas):not(svg):not(iframe):not([style*="background"]):not([style*="color"]) {
      background-color: transparent !important;
      border-color: var(--veloq-border) !important;
      color: inherit !important;
    }

    a { color: var(--veloq-link) !important; }
    a:visited { color: #a371f7 !important; }

    input, textarea, select {
      background-color: var(--veloq-surface) !important;
      color: var(--veloq-text) !important;
      border-color: var(--veloq-border) !important;
    }

    ::placeholder { color: var(--veloq-text-muted) !important; }

    ::selection { background: var(--veloq-accent) !important; color: white !important; }

    code, pre, kbd, samp {
      background: var(--veloq-surface-elevated) !important;
      color: #ffa657 !important;
    }

    table { border-color: var(--veloq-border) !important; }
    th, td { border-color: var(--veloq-border) !important; }

    hr { border-color: var(--veloq-border) !important; }

    blockquote { border-color: var(--veloq-border) !important; color: var(--veloq-text-muted) !important; }

    [style*="background"], [style*="color"] {
      background-color: inherit !important;
      color: inherit !important;
    }

    img, video, picture, canvas, svg {
      filter: none !important;
      opacity: 1 !important;
    }

    [data-veloq-dark-ignore],
    [data-veloq-dark-ignore] * {
      background-color: initial !important;
      color: initial !important;
      border-color: initial !important;
    }
  `;

  let enabled = false;
  let styleEl = null;

  function applyDarkMode(enable) {
    enabled = enable;
    if (enable) {
      if (!styleEl) {
        styleEl = document.createElement('style');
        styleEl.id = STYLE_ID;
        styleEl.textContent = DARK_CSS;
        document.documentElement.appendChild(styleEl);
      }
      document.documentElement.setAttribute('data-veloq-dark', 'true');
    } else {
      if (styleEl) {
        styleEl.remove();
        styleEl = null;
      }
      document.documentElement.removeAttribute('data-veloq-dark');
    }
  }

  function init() {
    window.addEventListener('veloq-config-update', (e) => {
      if (e.detail && typeof e.detail.smart_dark_enabled === 'boolean') {
        applyDarkMode(e.detail.smart_dark_enabled);
      }
    });
  }

  if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', init, { once: true });
  } else {
    init();
  }

  window.veloqSmartDark = { applyDarkMode };
})();
)VELOQ";


inline constexpr char kVeloqSearchSkinRuntime[] = R"VELOQ(
(() => {
  'use strict';
  if (window.__veloqSearchSkinV11) return;
  const host = location.hostname || '';
  if (!/(^|\.)google\./i.test(host)) return;
  const path = location.pathname || '/';
  const isSearchPage = path.startsWith('/search') || path === '/' || path.startsWith('/webhp');
  if (!isSearchPage) return;
  window.__veloqSearchSkinV11 = true;

  const VELOQ_REAL_LOGO = 'data:image/png;base64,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';

  let T = {};
  let themeRev = 0;
  let lastAppKey = '';
  let initialGoogleDark = null;

  function computePalette(app) {
    app = app || {};
    const theme = app.theme || 'frost';
    const isIncognito = theme === 'incognito';
    const wallMode = isIncognito ? 'theme' : (app.wallpaperMode || 'theme');
    const wallUrl = isIncognito ? '' : (app.wallpaperUrl || '');
    const isCustomWall = !isIncognito && (wallMode === 'photo' || wallMode === 'animated') && !!wallUrl;
    const isCrystal = !isIncognito && !isCustomWall && theme === 'crystal';
    const isVelvet = !isIncognito && !isCustomWall && theme === 'velvet';
    const isDark = isIncognito
      ? true
      : ((isCustomWall || isCrystal)
          ? !!app.isDark
          : (theme === 'obsidian' || theme === 'onyx'));

    const accent = isIncognito
      ? '#a78bfa'
      : ((isCustomWall && app.accent)
          ? app.accent
          : (isVelvet ? '#7c3aed' : (isCrystal ? (isDark ? '#7dd3fc' : '#0284c7') : (isDark ? '#7dd3fc' : '#0078d4'))));

    // veloq_crystal_live_v20: Keep pageBg 100% transparent in Crystal Glass so live Windows 11 Acrylic shines right through!
    const pageBg = ((isCustomWall && wallUrl) || isCrystal)
      ? 'transparent'
      : (isIncognito
          ? 'radial-gradient(circle at 15% 10%, rgba(167,139,250,0.16), transparent 42%), radial-gradient(circle at 85% 16%, rgba(99,102,241,0.14), transparent 44%), linear-gradient(180deg, #0b0914 0%, #120f1e 55%, #090710 100%)'
          : (isDark
              ? 'radial-gradient(circle at 14% 10%, rgba(125,211,252,0.16), transparent 40%), radial-gradient(circle at 86% 14%, rgba(129,140,248,0.16), transparent 44%), linear-gradient(180deg, #06080e 0%, #0b0f18 52%, #070a11 100%)'
              : (isVelvet
                  ? 'radial-gradient(circle at 12% 10%, rgba(167,139,250,0.46), transparent 45%), radial-gradient(circle at 86% 14%, rgba(251,146,60,0.28), transparent 45%), radial-gradient(circle at 50% 90%, rgba(125,211,252,0.36), transparent 48%), linear-gradient(155deg, #ede4fd 0%, #fceef2 50%, #e4f2fd 100%)'
                  : 'radial-gradient(circle at 12% 8%, rgba(125,211,252,0.28), transparent 38%), radial-gradient(circle at 86% 12%, rgba(196,181,253,0.24), transparent 42%), linear-gradient(180deg, #edf4fc 0%, #f5f8fe 45%, #f9fbff 100%)')));

    /* veloq_final_v21 */
    const veilBg = isCustomWall
      ? (isDark ? 'rgba(8, 12, 22, 0.72)' : 'rgba(246, 250, 255, 0.78)')
      : (isCrystal
          ? (isDark ? 'rgba(8, 12, 22, 0.70)' : 'rgba(244, 248, 255, 0.72)')
          : (isDark ? 'rgba(7, 11, 20, 0.56)' : 'rgba(255, 255, 255, 0.46)'));

    const headerBg = isIncognito
      ? 'rgba(18, 15, 30, 0.88)'
      : (isCustomWall
          ? (isDark ? 'rgba(12, 16, 26, 0.92)' : 'rgba(255, 255, 255, 0.94)')
          : (isCrystal
              ? (isDark ? 'rgba(14, 20, 34, 0.72)' : 'rgba(255, 255, 255, 0.76)')
              : (isDark
                  ? 'rgba(12, 16, 26, 0.86)'
                  : (isVelvet ? 'rgba(248, 242, 255, 0.88)' : 'rgba(255, 255, 255, 0.88)'))));

    const cardBg = isIncognito
      ? 'rgba(26, 22, 42, 0.86)'
      : (isCustomWall
          ? (isDark ? 'rgba(16, 22, 36, 0.89)' : 'rgba(255, 255, 255, 0.92)')
          : (isCrystal
              ? (isDark ? 'rgba(14, 20, 34, 0.68)' : 'rgba(255, 255, 255, 0.76)')
              : (isDark
                  ? 'rgba(18, 25, 40, 0.80)'
                  : (isVelvet ? 'rgba(255, 251, 255, 0.88)' : 'rgba(255, 255, 255, 0.88)'))));

    const searchInputBg = isIncognito
      ? 'rgba(26, 22, 42, 0.94)'
      : (isCustomWall
          ? (isDark ? 'rgba(22, 29, 46, 0.96)' : 'rgba(255, 255, 255, 0.97)')
          : (isCrystal
              ? (isDark ? 'rgba(18, 25, 40, 0.80)' : 'rgba(255, 255, 255, 0.86)')
              : (isDark ? 'rgba(20, 26, 40, 0.95)' : 'rgba(255, 255, 255, 0.95)')));

    const aiPanelBg = isIncognito
      ? 'rgba(24, 20, 40, 0.88)'
      : (isCustomWall
          ? (isDark ? 'rgba(16, 22, 36, 0.91)' : 'rgba(255, 255, 255, 0.94)')
          : (isCrystal
              ? (isDark ? 'rgba(14, 20, 34, 0.72)' : 'rgba(255, 255, 255, 0.78)')
              : (isDark
                  ? 'rgba(18, 25, 40, 0.82)'
                  : (isVelvet ? 'rgba(252, 247, 255, 0.91)' : 'rgba(255, 255, 255, 0.91)'))));

    const drawerBg = isIncognito
      ? 'rgba(18, 15, 30, 0.97)'
      : (isCrystal
          ? (isDark ? 'rgba(12, 18, 30, 0.94)' : 'rgba(246, 250, 255, 0.94)')
          : (isDark
              ? 'rgba(12, 16, 26, 0.97)'
              : (isVelvet ? 'rgba(248, 241, 255, 0.97)' : 'rgba(248, 251, 255, 0.97)')));

    const aiBubbleBg = isIncognito
      ? 'rgba(44, 36, 72, 0.90)'
      : (isCrystal
          ? (isDark ? 'rgba(24, 34, 54, 0.76)' : 'rgba(232, 242, 255, 0.84)')
          : (isDark
              ? 'rgba(30, 41, 62, 0.88)'
              : (isVelvet ? 'rgba(235, 224, 253, 0.96)' : 'rgba(224, 238, 254, 0.96)')));

    const cardBorder = isIncognito
      ? 'rgba(196, 181, 253, 0.22)'
      : (isCrystal
          ? (isDark ? 'rgba(255, 255, 255, 0.22)' : 'rgba(255, 255, 255, 0.72)')
          : (isDark
              ? 'rgba(226, 236, 255, 0.16)'
              : (isVelvet ? 'rgba(196, 176, 235, 0.76)' : 'rgba(194, 212, 236, 0.84)')));

    const glassHighlight = isCrystal
      ? (isDark ? ', inset 0 1px 0 rgba(255, 255, 255, 0.14)' : ', inset 0 1px 0 rgba(255, 255, 255, 0.72)')
      : '';

    const textMain = isDark ? '#f1f5f9' : '#0f172a';
    const textSoft = isDark ? '#cbd5e1' : '#334155';
    const textMuted = isDark ? '#94a3b8' : '#475569';
    const iconInk = isDark ? '#e2e8f0' : '#1e293b';
    const linkColor = isDark ? '#7dd3fc' : accent;

    return {
      theme, isIncognito, wallMode, wallUrl, isCustomWall, isCrystal, isVelvet, isDark,
      accent, pageBg, veilBg, headerBg, cardBg, searchInputBg, aiPanelBg, drawerBg, aiBubbleBg,
      cardBorder, glassHighlight, textMain, textSoft, textMuted, iconInk, linkColor
    };
  }

  /* veloq_clean_stable_v18: Strict udm=50 detection — NEVER breaks normal /search or homepage */
  function isAiModeNow() {
    try {
      return new URLSearchParams(location.search).get('udm') === '50';
    } catch {}
    return false;
  }

  function parseRgb(str) {
    if (!str || str === 'transparent' || str === 'rgba(0, 0, 0, 0)') return null;
    const m = str.match(/rgba?\(\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)(?:\s*,\s*([\d.]+))?\s*\)/);
    if (!m) return null;
    return { r: +m[1], g: +m[2], b: +m[3], a: m[4] === undefined ? 1 : +m[4] };
  }

  function isColoredAccentBg(rgb) {
    if (!rgb || rgb.a < 0.35) return false;
    return (Math.max(rgb.r, rgb.g, rgb.b) - Math.min(rgb.r, rgb.g, rgb.b)) > 42;
  }

  function hasAccentAncestor(el) {
    let cur = el;
    for (let depth = 0; cur && depth < 4; depth++) {
      if (cur.classList && (cur.classList.contains('veloq-brand-ai-tag') || cur.classList.contains('veloq-showmore-btn'))) return true;
      const bg = parseRgb(getComputedStyle(cur).backgroundColor);
      if (isColoredAccentBg(bg)) return true;
      cur = cur.parentElement;
    }
    return false;
  }

  function detectInitialGooglePolarity() {
    if (initialGoogleDark !== null || !document.body) return;
    const bBg = parseRgb(getComputedStyle(document.body).backgroundColor);
    const hBg = parseRgb(getComputedStyle(document.documentElement).backgroundColor);
    const bg = (bBg && bBg.a > 0.5) ? bBg : ((hBg && hBg.a > 0.5) ? hBg : null);
    if (bg) {
      initialGoogleDark = (0.299 * bg.r + 0.587 * bg.g + 0.114 * bg.b) < 110;
    } else {
      const txt = parseRgb(getComputedStyle(document.body).color);
      if (txt) initialGoogleDark = (0.299 * txt.r + 0.587 * txt.g + 0.114 * txt.b) > 155;
    }
  }

  function buildCss() {
    return `
    :root {
      --veloq-accent: ${T.accent};
      color-scheme: ${T.isDark ? 'dark' : 'light'} !important;
      --xhUGwc: transparent !important;
      --COEmY: ${T.textMain} !important;
      --YLNNHc: ${T.textMain} !important;
      --bbQxAb: ${T.textSoft} !important;
      --IXoxUe: ${T.textMuted} !important;
      --jkqx2: ${T.linkColor} !important;
      --mXZkqc: ${T.cardBorder} !important;
      --gS5jXb: ${T.cardBorder} !important;
      --EpFNW: ${T.aiPanelBg} !important;
      --aPB61c: ${T.aiPanelBg} !important;
      --BRLwE: ${T.aiBubbleBg} !important;
      --m3c1: ${T.textMain} !important;
      --m3c2: ${T.aiPanelBg} !important;
      --m3c5: ${T.aiPanelBg} !important;
      --m3c6: ${T.aiBubbleBg} !important;
      --m3c7: ${T.aiBubbleBg} !important;
      --m3c9: ${T.textMain} !important;
      --m3c10: ${T.textSoft} !important;
      --m3c11: ${T.textMain} !important;
      --m3c12: ${T.accent} !important;
      --m3c15: ${T.accent} !important;
      --m3c17: ${T.cardBorder} !important;
      --m3c22: ${T.aiPanelBg} !important;
    }

    #veloq-page-backdrop {
      position: fixed !important;
      inset: 0 !important;
      z-index: -2 !important;
      overflow: hidden !important;
      pointer-events: none !important;
    }
    #veloq-page-backdrop img,
    #veloq-page-backdrop video {
      width: 100% !important;
      height: 100% !important;
      object-fit: cover !important;
      display: block !important;
      filter: blur(14px) saturate(118%) !important;
      transform: scale(1.06) !important;
    }
    #veloq-page-veil {
      position: fixed !important;
      inset: 0 !important;
      z-index: -1 !important;
      pointer-events: none !important;
      background: ${T.veilBg} !important;
    }

    html {
      background: ${T.pageBg} !important;
      ${(T.isCrystal || T.isCustomWall) ? 'background-color: transparent !important;' : ''}
      background-attachment: fixed !important;
      color-scheme: ${T.isDark ? 'dark' : 'light'} !important;
    }
    ${T.isCrystal ? `
    html.veloq-ai-mode [role="main"] p, html.veloq-ai-mode [role="main"] li,
    html.veloq-ai-mode [role="main"] span, html.veloq-ai-mode [role="main"] h1,
    html.veloq-ai-mode [role="main"] h2, html.veloq-ai-mode [role="main"] h3,
    html:not(.veloq-ai-mode) #hdtb a, html:not(.veloq-ai-mode) #hdtb span,
    .veloq-brand-wrap {
      text-shadow: ${T.isDark ? '0 1px 6px rgba(0, 0, 0, 0.72)' : '0 1px 4px rgba(255, 255, 255, 0.78)'} !important;
    }` : ''}
    body {
      background: transparent !important;
      font-family: "Segoe UI Variable", "Segoe UI", system-ui, -apple-system, sans-serif !important;
      color: ${T.textMain} !important;
    }

    html:not(.veloq-ai-mode) #cnt,
    html:not(.veloq-ai-mode) #rcnt,
    html:not(.veloq-ai-mode) #center_col,
    html:not(.veloq-ai-mode) #main,
    html:not(.veloq-ai-mode) #botstuff,
    html:not(.veloq-ai-mode) .appbar,
    html:not(.veloq-ai-mode) #extabar {
      background-color: transparent !important;
    }
    html:not(.veloq-ai-mode) .sfbg,
    html:not(.veloq-ai-mode) #hdtb {
      background: ${T.headerBg} !important;
      border-bottom: 1px solid ${T.cardBorder} !important;
    }
    html:not(.veloq-ai-mode) #searchform {
      background: transparent !important;
    }
    html:not(.veloq-ai-mode) #searchform.minidiv,
    html:not(.veloq-ai-mode) .minidiv .sfbg {
      background: ${T.drawerBg} !important;
      background-color: ${T.drawerBg} !important;
      border-bottom: 1px solid ${T.cardBorder} !important;
      box-shadow: 0 6px 22px rgba(15, 23, 42, ${T.isDark ? '0.42' : '0.10'}) !important;
    }
    html:not(.veloq-ai-mode) .RNNXgb {
      background: ${T.searchInputBg} !important;
      border: 1px solid ${T.cardBorder} !important;
      border-radius: 999px !important;
    }
    html:not(.veloq-ai-mode) .RNNXgb:hover,
    html:not(.veloq-ai-mode) .RNNXgb:focus-within {
      border-color: ${T.accent} !important;
    }
    form[role="search"]:focus-within,
    .A8SBwf:focus-within,
    .o3j99.ikrT4e:focus-within,
    .RNNXgb:focus-within {
      position: relative !important;
      z-index: 9998 !important;
    }
    .UUbT9, .aajZCb, .OBMEnb, .G43f7e, form[role="search"] [role="listbox"] {
      background: ${T.drawerBg} !important;
      background-color: ${T.drawerBg} !important;
      color: ${T.textMain} !important;
      border-color: ${T.cardBorder} !important;
    }
    .UUbT9, .aajZCb {
      border: 1px solid ${T.cardBorder} !important;
      border-radius: 0 0 22px 22px !important;
      box-shadow: 0 14px 36px rgba(15, 23, 42, ${T.isDark ? '0.48' : '0.16'}) !important;
      z-index: 9999 !important;
    }
    .UUbT9 *, .aajZCb *, .OBMEnb * {
      color: ${T.textMain} !important;
    }
    .sbct.sbhl, .G43f7e li[aria-selected="true"], .G43f7e li:hover {
      background: ${T.aiBubbleBg} !important;
    }
    iframe[name="callout"], iframe[src*="og/promo"],
    [aria-label*="Choose Chrome"], [aria-label*="Download Chrome"],
    #hats-survey, .hats-survey, [class*="hats-"], [id*="hats-"],
    .veloq-google-survey-hidden {
      display: none !important;
    }
    html:not(.veloq-ai-mode) #rso .MjjYud > div:has(h3, .VwiC3b, a[href^="http"]):not(:has(table.AaVjTc)),
    html:not(.veloq-ai-mode) #rhs .kp-wholepage,
    html:not(.veloq-ai-mode) #rhs .osrp-blk {
      background: ${T.cardBg} !important;
      backdrop-filter: blur(12px) saturate(150%) !important;
      -webkit-backdrop-filter: blur(12px) saturate(150%) !important;
      border: 1px solid ${T.cardBorder} !important;
      border-radius: 16px !important;
      padding: 14px 18px !important;
      margin-bottom: 12px !important;
      box-shadow: 0 6px 20px rgba(15, 23, 42, ${T.isDark ? '0.26' : '0.05'})${T.glassHighlight} !important;
    }

    /* veloq_stable_v12: keep exact visuals without backdrop-filter/position traps */
    html:not(.veloq-ai-mode) .veloq-ai-overview-card {
      background: ${T.cardBg} !important;
      border: 1px solid ${T.cardBorder} !important;
      border-radius: 20px !important;
      padding: 16px 20px !important;
      margin-bottom: 16px !important;
      box-shadow: 0 8px 26px rgba(15, 23, 42, ${T.isDark ? '0.30' : '0.07'})${T.glassHighlight} !important;
    }
    html:not(.veloq-ai-mode) .veloq-aio-composer {
      background: ${T.searchInputBg} !important;
      border: 1px solid ${T.cardBorder} !important;
      border-radius: 22px !important;
      box-shadow: 0 8px 26px rgba(15, 23, 42, ${T.isDark ? '0.42' : '0.10'})${T.glassHighlight} !important;
    }
    .veloq-aio-composer textarea,
    .veloq-aio-composer input,
    .veloq-aio-composer [contenteditable="true"] {
      background: transparent !important;
      color: ${T.textMain} !important;
      caret-color: ${T.accent} !important;
    }
    .veloq-aio-composer textarea::placeholder,
    .veloq-aio-composer input::placeholder {
      color: ${T.textMuted} !important;
    }
    html:not(.veloq-ai-mode) .veloq-aio-subcard {
      background: ${T.aiBubbleBg} !important;
      backdrop-filter: blur(12px) saturate(155%) !important;
      -webkit-backdrop-filter: blur(12px) saturate(155%) !important;
      border: 1px solid ${T.cardBorder} !important;
      border-radius: 14px !important;
    }
    .veloq-showmore-btn {
      opacity: 1 !important;
      visibility: visible !important;
      background: ${T.aiBubbleBg} !important;
      color: ${T.textMain} !important;
      border: 1px solid ${T.accent} !important;
      border-radius: 999px !important;
      font-weight: 700 !important;
      box-shadow: 0 4px 14px rgba(15, 23, 42, ${T.isDark ? '0.28' : '0.08'}) !important;
    }
    .veloq-showmore-btn * {
      color: ${T.textMain} !important;
      fill: ${T.iconInk} !important;
    }

    .veloq-ai-drawer {
      background: ${T.drawerBg} !important;
      background-color: ${T.drawerBg} !important;
      border-right: 1px solid ${T.cardBorder} !important;
      box-shadow: 10px 0 36px rgba(0, 0, 0, ${T.isDark ? '0.45' : '0.14'}) !important;
    }

    /* AI Mode clean transparent canvas + zero left-edge overlap */
    html.veloq-ai-mode body,
    html.veloq-ai-mode #main,
    html.veloq-ai-mode #cnt,
    html.veloq-ai-mode #rcnt {
      background-color: transparent !important;
      color: ${T.textMain} !important;
    }
    html.veloq-ai-mode textarea,
    html.veloq-ai-mode input,
    html.veloq-ai-mode [contenteditable="true"] {
      color: ${T.textMain} !important;
      caret-color: ${T.accent} !important;
    }
    html.veloq-ai-mode textarea::placeholder,
    html.veloq-ai-mode input::placeholder {
      color: ${T.textMuted} !important;
    }
    html.veloq-ai-mode a:not([href*="ServiceLogin"]):not([aria-label="Sign in"]):not(.gb_Ua):not(.gb_Va):not(.gb_Za) {
      color: ${T.linkColor};
    }

    #gbwa, a[aria-label*="Google apps"], div[data-ogsr-up] .gb_d,
    #footcnt, #fbar, .fbar, footer, [role="contentinfo"], .c93Gbe, .o3j99.c93Gbe,
    #SIvCob, .b2hzT,
    .veloq-hidden-google-sprite,
    .veloq-dup-logo-hidden {
      display: none !important;
    }
    a[title="Go to Google Home"]:not(.veloq-brand-wrap):not(.veloq-rail-logo):not(:has(.veloq-brand-wrap)):not(:has(.veloq-rail-logo)),
    a[aria-label="Go to Google Home"]:not(.veloq-brand-wrap):not(.veloq-rail-logo):not(:has(.veloq-brand-wrap)):not(:has(.veloq-rail-logo)),
    img[src*="googlelogo" i]:not(.veloq-brand-img):not(.veloq-brand-img-sm) {
      opacity: 0 !important;
    }

    .veloq-pager-table {
      margin: 22px auto 12px !important;
      border-collapse: separate !important;
      border-spacing: 6px 0 !important;
    }
    .veloq-pager-table td {
      vertical-align: middle !important;
      padding: 0 !important;
    }
    .veloq-pager-table svg,
    .veloq-pager-table img,
    .veloq-pager-table span:empty,
    .veloq-pager-table div:empty,
    .veloq-pager-table .SJajHc,
    .veloq-pager-table .NVbCr,
    .veloq-pager-table .csb {
      display: none !important;
    }
    .veloq-pager-table span,
    .veloq-pager-table div,
    .veloq-pager-table a,
    .veloq-pager-table td {
      background-image: none !important;
      -webkit-mask-image: none !important;
      mask-image: none !important;
    }
    .veloq-pager-table a,
    .veloq-pager-table td.YyVfkd {
      display: inline-flex !important;
      align-items: center !important;
      justify-content: center !important;
      min-width: 34px !important;
      height: 34px !important;
      padding: 0 11px !important;
      border-radius: 999px !important;
      background: ${T.cardBg} !important;
      border: 1px solid ${T.cardBorder} !important;
      color: ${T.textMain} !important;
      font-weight: 600 !important;
      font-size: 13px !important;
      text-decoration: none !important;
    }
    .veloq-pager-table td.YyVfkd {
      background: ${T.accent} !important;
      border-color: ${T.accent} !important;
      color: #ffffff !important;
    }
    .veloq-pager-table a:hover {
      border-color: ${T.accent} !important;
      color: ${T.linkColor} !important;
    }
    .veloq-pager-brand {
      display: flex !important;
      align-items: center !important;
      justify-content: center !important;
      gap: 8px !important;
      margin: 18px auto 6px !important;
      font-size: 15px !important;
      font-weight: 800 !important;
      color: ${T.textMain} !important;
      letter-spacing: -0.02em !important;
    }
    .veloq-pager-brand img {
      width: 24px !important;
      height: 24px !important;
      border-radius: 50% !important;
    }

    .veloq-brand-wrap {
      display: inline-flex !important;
      align-items: center !important;
      gap: 7px !important;
      text-decoration: none !important;
      color: ${T.textMain} !important;
      font-weight: 800 !important;
      font-size: 17px !important;
      letter-spacing: -0.025em !important;
      padding: 2px 6px 2px 2px !important;
      margin: 0 !important;
      line-height: 1 !important;
      white-space: nowrap !important;
      flex-shrink: 0 !important;
      background: transparent !important;
    }
    #logo.veloq-brand-wrap, a#logo.veloq-brand-wrap, .logo a.veloq-brand-wrap, .logo .veloq-brand-wrap {
      opacity: 1 !important;
      visibility: visible !important;
      position: relative !important;
      z-index: 60 !important;
      font-size: 15.5px !important;
      gap: 5px !important;
      padding: 0 !important;
    }
    #logo.veloq-brand-wrap .veloq-brand-img,
    a#logo.veloq-brand-wrap .veloq-brand-img,
    .logo .veloq-brand-wrap .veloq-brand-img {
      width: 22px !important;
      height: 22px !important;
    }
    .veloq-brand-compact-icon .veloq-brand-text,
    .veloq-brand-compact-icon .veloq-brand-ai-tag {
      display: none !important;
    }
    .veloq-brand-hidden-narrow {
      opacity: 0 !important;
      pointer-events: none !important;
    }
    .veloq-brand-img {
      width: 26px !important;
      height: 26px !important;
      border-radius: 50% !important;
      object-fit: contain !important;
      display: inline-block !important;
      flex-shrink: 0 !important;
    }
    .veloq-brand-img-sm {
      width: 24px !important;
      height: 24px !important;
      border-radius: 50% !important;
      object-fit: contain !important;
      display: inline-block !important;
      flex-shrink: 0 !important;
    }
    .veloq-brand-ai-tag {
      font-size: 10.5px !important;
      font-weight: 700 !important;
      padding: 2px 7px !important;
      border-radius: 999px !important;
      background: ${T.accent} !important;
      color: #ffffff !important;
      letter-spacing: 0.03em !important;
    }
  ` + (T.isDark ? `
    /* Veloq Guest/Dark Zero-Blink & High-Contrast CSS Override */
    :root, html, body {
      color-scheme: dark !important;
      --xhUGwc: transparent !important;
      --EpFNW: rgba(18, 22, 34, 0.86) !important;
      --COEmY: #eef2ff !important;
      --YLNNHc: #f1f5f9 !important;
      --bbQxAb: #cbd5e1 !important;
      --IXoxUe: #94a3b8 !important;
      --jkRYmd: #8ab4f8 !important;
      --rrJJUc: #8ab4f8 !important;
      --TMYS9: #8ab4f8 !important;
      --gS5jXb: rgba(255, 255, 255, 0.12) !important;
      --mXZkqc: rgba(255, 255, 255, 0.14) !important;
      --jINu6c: #8ab4f8 !important;
      --v7W49e: rgba(18, 22, 34, 0.86) !important;
    }
    #rcnt, #center_col, #rso, #rhs, #taw, #topstuff, #botstuff,
    .M8OgIe, .veloq-ai-overview-card {
      color: #edf2ff !important;
    }
    #rcnt p, #rcnt li, #rcnt span, #rcnt td, #rcnt th, #rcnt strong, #rcnt b, #rcnt em,
    .VwiC3b, .yXK7lf, .MUxGbd, .hgKElc, .ILfuVd, .wDYxhc, .LGOjhe, .YmvwI,
    .veloq-ai-overview-card p, .veloq-ai-overview-card li, .veloq-ai-overview-card span,
    .veloq-ai-overview-card div {
      color: #e6ecf8 !important;
    }
    #rcnt h1, #rcnt h2, #rcnt h3, #rso h3, .LC20lb, .DKV0Md {
      color: #93c5fd !important;
    }
    #rcnt a:not([href*="ServiceLogin"]):not([aria-label="Sign in"]),
    #rso a:not([href*="ServiceLogin"]):not([aria-label="Sign in"]),
    #rhs a:not([href*="ServiceLogin"]):not([aria-label="Sign in"]),
    .veloq-ai-overview-card a:not([href*="ServiceLogin"]):not([aria-label="Sign in"]) {
      color: #8ab4f8 !important;
    }
    #rcnt a:visited, #rso a:visited {
      color: #c4b5fd !important;
    }
    #rcnt cite, .tjvcx, .qLRx3b, .ylgVCe, .LEwnzc {
      color: #94a3b8 !important;
    }
    /* Crisp Dark Composer & Inputs (Search + AI Mode) */
    textarea, input[type="text"], input[type="search"], [contenteditable="true"], [role="textbox"] {
      color: #f8fafc !important;
      caret-color: #93c5fd !important;
      background-color: transparent !important;
    }
    textarea::placeholder, input::placeholder {
      color: #94a3b8 !important;
      opacity: 1 !important;
    }
    form[role="search"] > div, .RNNXgb, .A8SBwf .RNNXgb, .aajZCb,
    html:not(.veloq-ai-mode) .veloq-aio-composer, [role="listbox"] {
      background-color: rgba(20, 24, 38, 0.90) !important;
      border-color: rgba(255, 255, 255, 0.14) !important;
      color: #f1f5f9 !important;
    }
    /* Kill white Show-More fade curtains & white cards immediately */
    .M8OgIe [style*="linear-gradient"]:not(.veloq-showmore-curtain),
    .veloq-ai-overview-card [style*="linear-gradient"]:not(.veloq-showmore-curtain),
    #rcnt [style*="255, 255, 255"]:not(.veloq-showmore-curtain),
    #rcnt [style*="#fff"]:not(.veloq-showmore-curtain),
    #rcnt [style*="#ffffff"]:not(.veloq-showmore-curtain) {
      background-image: none !important;
    }
    .veloq-showmore-btn, .veloq-showmore-btn * {
      background-color: rgba(28, 34, 52, 0.92) !important;
      color: #f1f5f9 !important;
      border-color: rgba(255, 255, 255, 0.16) !important;
    }
    html.veloq-ai-mode #main, html.veloq-ai-mode #main p, html.veloq-ai-mode #main li,
    html.veloq-ai-mode #main span, html.veloq-ai-mode #main div,
    html.veloq-ai-mode [role="main"], html.veloq-ai-mode [role="main"] p,
    html.veloq-ai-mode [role="main"] li, html.veloq-ai-mode [role="main"] span,
    html.veloq-ai-mode [role="main"] div, html.veloq-ai-mode [role="main"] strong,
    html.veloq-ai-mode [role="main"] b, html.veloq-ai-mode [role="main"] h1,
    html.veloq-ai-mode [role="main"] h2, html.veloq-ai-mode [role="main"] h3,
    html.veloq-ai-mode .veloq-ai-drawer, html.veloq-ai-mode .veloq-ai-drawer span,
    html.veloq-ai-mode .veloq-ai-drawer div, html.veloq-ai-mode .veloq-ai-drawer p,
    html.veloq-ai-mode .veloq-ai-drawer a {
      color: #f1f5f9 !important;
    }
    html.veloq-ai-mode [role="main"] a[href],
    html.veloq-ai-mode #main a[href] {
      color: #93c5fd !important;
    }
  ` : `
    /* Deterministic Light Mode tokens & text contrast (Frost / Velvet / Guest / Crystal Light) */
    :root, html, body {
      color-scheme: light !important;
      --xhUGwc: transparent !important;
      --COEmY: #0f172a !important;
      --YLNNHc: #0f172a !important;
      --bbQxAb: #334155 !important;
      --IXoxUe: #475569 !important;
      --EpFNW: rgba(255, 255, 255, 0.92) !important;
      --aPB61c: rgba(255, 255, 255, 0.92) !important;
      --v7W49e: rgba(255, 255, 255, 0.92) !important;
      --gS5jXb: rgba(15, 23, 42, 0.12) !important;
      --mXZkqc: rgba(15, 23, 42, 0.14) !important;
      --m3c1: #0f172a !important;
      --m3c2: rgba(255, 255, 255, 0.92) !important;
      --m3c3: rgba(241, 245, 249, 0.94) !important;
      --m3c4: rgba(241, 245, 249, 0.94) !important;
      --m3c5: rgba(255, 255, 255, 0.94) !important;
      --m3c6: ${T.aiBubbleBg} !important;
      --m3c7: ${T.aiBubbleBg} !important;
      --m3c8: rgba(226, 236, 250, 0.92) !important;
      --m3c9: #0f172a !important;
      --m3c10: #334155 !important;
      --m3c11: #0f172a !important;
      --m3c13: rgba(241, 245, 249, 0.94) !important;
      --m3c14: rgba(226, 236, 250, 0.92) !important;
      --m3c16: rgba(241, 245, 249, 0.95) !important;
      --m3c18: rgba(241, 245, 249, 0.95) !important;
      --m3c19: rgba(248, 250, 252, 0.96) !important;
      --m3c20: rgba(241, 245, 249, 0.95) !important;
      --m3c21: rgba(226, 236, 250, 0.94) !important;
      --m3c22: rgba(255, 255, 255, 0.94) !important;
      --m3c23: rgba(241, 245, 249, 0.95) !important;
      --m3c24: rgba(226, 236, 250, 0.94) !important;
    }
    #rcnt, #center_col, #rso, #rhs, .M8OgIe, .veloq-ai-overview-card {
      color: #0f172a !important;
    }
    .veloq-ai-overview-card p, .veloq-ai-overview-card li, .veloq-ai-overview-card span,
    .veloq-ai-overview-card strong, .veloq-ai-overview-card div,
    html.veloq-ai-mode [role="main"] p, html.veloq-ai-mode [role="main"] li,
    html.veloq-ai-mode [role="main"] strong, html.veloq-ai-mode [role="main"] h1,
    html.veloq-ai-mode [role="main"] h2, html.veloq-ai-mode [role="main"] h3 {
      color: #0f172a !important;
    }
    textarea, input[type="text"], input[type="search"], [contenteditable="true"], [role="textbox"] {
      color: #0f172a !important;
      caret-color: ${T.accent} !important;
    }
  `) + `
    /* Authoritative Show-More Fade Curtain & Opaque Floating Composer */
    .veloq-ai-overview-card .veloq-showmore-curtain,
    .veloq-showmore-curtain {
      background-color: transparent !important;
      background-image: linear-gradient(to bottom, transparent 0%, ${T.drawerBg} 24%, ${T.drawerBg} 100%) !important;
      padding-bottom: 14px !important;
      z-index: 20 !important;
    }
    .veloq-showmore-btn {
      background: ${T.drawerBg} !important;
      background-color: ${T.drawerBg} !important;
      position: relative !important;
      z-index: 25 !important;
    }
    html:not(.veloq-ai-mode) .veloq-aio-composer {
      background: ${T.drawerBg} !important;
      background-color: ${T.drawerBg} !important;
      border: 1px solid ${T.cardBorder} !important;
      border-radius: 22px !important;
      box-shadow: 0 10px 30px rgba(15, 23, 42, ${T.isDark ? '0.52' : '0.16'}) !important;
      position: relative !important;
      z-index: 40 !important;
    }
    html:not(.veloq-ai-mode) .veloq-aio-dock-shell {
      background: linear-gradient(to bottom, transparent 0%, ${T.drawerBg} 28%, ${T.drawerBg} 100%) !important;
      z-index: 39 !important;
    }
    .veloq-light-icon-btn {
      background: ${T.aiBubbleBg} !important;
      background-color: ${T.aiBubbleBg} !important;
      color: ${T.iconInk} !important;
      border: 1px solid ${T.cardBorder} !important;
    }
    .veloq-light-icon-btn::before,
    .veloq-light-icon-btn::after {
      background: transparent !important;
      background-color: transparent !important;
    }
    .veloq-light-icon-btn svg,
    .veloq-light-icon-btn svg path {
      color: ${T.iconInk} !important;
    }
  `;
  }

  let lastCssRev = -1;
  function injectOrUpdateStyle() {
    const target = document.head || document.documentElement;
    if (!target) return;
    let style = document.getElementById('veloq-search-skin-v11');
    if (!style) {
      style = document.createElement('style');
      style.id = 'veloq-search-skin-v11';
      target.appendChild(style);
      lastCssRev = -1;
    }
    if (lastCssRev !== themeRev) {
      lastCssRev = themeRev;
      style.textContent = buildCss();
    }
  }

  function syncWallpaperBackdrop() {
    if (!document.body) return;
    const oldWrap = document.getElementById('veloq-page-backdrop');
    const oldVeil = document.getElementById('veloq-page-veil');

    // In Crystal Glass: mount ONLY whisper-thin veil (NO static image!) so LIVE Windows 11 Acrylic shines through!
    if (T.isCrystal) {
      if (oldWrap) oldWrap.remove();
      if (!oldVeil) {
        const veil = document.createElement('div');
        veil.id = 'veloq-page-veil';
        document.body.prepend(veil);
      }
      return;
    }

    if (!T.isCustomWall || !T.wallUrl) {
      if (oldWrap) oldWrap.remove();
      if (oldVeil) oldVeil.remove();
      return;
    }
    if (oldWrap && oldWrap.dataset.wallUrl === T.wallUrl) return;
    if (oldWrap) oldWrap.remove();
    if (oldVeil) oldVeil.remove();

    const wrap = document.createElement('div');
    wrap.id = 'veloq-page-backdrop';
    wrap.dataset.wallUrl = T.wallUrl;
    if (T.wallUrl.startsWith('data:video/')) {
      const v = document.createElement('video');
      v.src = T.wallUrl;
      v.autoplay = true;
      v.loop = true;
      v.muted = true;
      v.playsInline = true;
      wrap.appendChild(v);
    } else {
      const img = document.createElement('img');
      img.src = T.wallUrl;
      img.alt = '';
      wrap.appendChild(img);
    }
    const veil = document.createElement('div');
    veil.id = 'veloq-page-veil';
    document.body.prepend(veil);
    document.body.prepend(wrap);
  }

  function setFavicon() {
    const head = document.head;
    if (!head) return;
    let hasOurs = false;
    head.querySelectorAll('link[rel*="icon"]').forEach((el) => {
      if (el.getAttribute('href') === VELOQ_REAL_LOGO) hasOurs = true;
      else el.remove();
    });
    if (!hasOurs) {
      const link = document.createElement('link');
      link.rel = 'icon';
      link.type = 'image/png';
      link.href = VELOQ_REAL_LOGO;
      head.appendChild(link);
    }
  }

  function makeVeloqLogoNodes(aiMode, large) {
    const frag = document.createDocumentFragment();
    const img = document.createElement('img');
    img.className = 'veloq-brand-img';
    img.src = VELOQ_REAL_LOGO;
    img.alt = 'Veloq';
    if (large) { img.style.width = '46px'; img.style.height = '46px'; }
    const text = document.createElement('span');
    text.className = 'veloq-brand-text';
    text.textContent = 'Veloq';
    if (large) text.style.fontSize = '32px';
    frag.appendChild(img);
    frag.appendChild(text);
    if (aiMode) {
      const tag = document.createElement('span');
      tag.className = 'veloq-brand-ai-tag';
      tag.textContent = 'AI';
      frag.appendChild(tag);
    }
    return frag;
  }

  // Detects BOTH 4-color AND monochrome dark/light Google wordmarks (including inside AI Mode sidebar after opening!)
  function checkGoogleBrandSvg(svg) {
    if (!svg || svg.dataset.veloqChecked === 'v10') return 'skip';
    if (svg.closest('#rso, .RNNXgb, form, [role="combobox"], [role="tab"], #hdtb, .veloq-brand-wrap')) {
      svg.dataset.veloqChecked = 'v10';
      return 'skip';
    }
    const rect = svg.getBoundingClientRect();
    // Crucial: if inside a currently-closed or animating sidebar, DO NOT permanently mark checked!
    if (rect.width < 16 || rect.height < 12) return 'defer';

    const labelParts = [
      svg.getAttribute('aria-label') || '',
      svg.parentElement ? (svg.parentElement.getAttribute('aria-label') || '') : '',
      svg.parentElement ? (svg.parentElement.getAttribute('title') || '') : ''
    ].join(' ').toLowerCase();

    if (/voice|mic|lens|camera|image|clear|close|menu|search by|send|submit|attach|plus|add|sparkle|share|copy|thumb|sidebar|thread|history/.test(labelParts)) {
      svg.dataset.veloqChecked = 'v10';
      return 'skip';
    }
    if (labelParts.includes('google')) {
      return 'match';
    }

    const w = rect.width;
    const h = rect.height;
    if (w >= 50 && w <= 165 && h >= 15 && h <= 52) {
      const vb = (svg.getAttribute('viewBox') || '').trim();
      const paths = svg.querySelectorAll('path').length;
      const inChromeArea = !!svg.closest('header, nav, aside, [role="banner"], [role="navigation"], [role="dialog"], .veloq-ai-drawer, #searchform') || rect.top < 120;
      if (inChromeArea) {
        // 1) Official Google wordmark viewBoxes or 5-8 path wordmark (catches monochrome/hover sidebar logo!)
        if (/^0\s+0\s+(?:92\s+30|92\s+33|74\s+24|71\s+24|272\s+92|86\s+28|90\s+30|96\s+32)/.test(vb) || (paths >= 5 && paths <= 8)) {
          return 'match';
        }
        // 2) 4-color Google wordmark
        const html = svg.innerHTML.toLowerCase();
        let hits = 0;
        if (html.includes('#4285f4') || /66,\s*133,\s*244/.test(html)) hits++;
        if (html.includes('#ea4335') || /234,\s*67,\s*53/.test(html)) hits++;
        if (html.includes('#fbbc05') || html.includes('#fbbc04') || /251,\s*188/.test(html)) hits++;
        if (html.includes('#34a853') || /52,\s*168,\s*83/.test(html)) hits++;
        if (hits >= 3) return 'match';
      }
    }

    if (w >= 16 && w <= 46 && h >= 16 && h <= 46 && rect.left < 96 && rect.top < 140) {
      const htmlG = svg.innerHTML.toLowerCase();
      let ghits = 0;
      if (htmlG.includes('#4285f4') || /66,\s*133,\s*244/.test(htmlG)) ghits++;
      if (htmlG.includes('#ea4335') || /234,\s*67,\s*53/.test(htmlG)) ghits++;
      if (htmlG.includes('#fbbc05') || htmlG.includes('#fbbc04') || /251,\s*188/.test(htmlG)) ghits++;
      if (htmlG.includes('#34a853') || /52,\s*168,\s*83/.test(htmlG)) ghits++;
      if (ghits >= 3) return 'match';
    }

    svg.dataset.veloqChecked = 'v10';
    return 'skip';
  }

  function isElementActuallyVisible(el) {
    if (!el || !el.isConnected) return false;
    const r = el.getBoundingClientRect();
    if (r.width < 10 || r.height < 10 || r.right <= 0 || r.bottom <= 0) return false;
    let cur = el;
    for (let d = 0; cur && cur !== document.documentElement && d < 6; d++, cur = cur.parentElement) {
      const cs = getComputedStyle(cur);
      if (cs.display === 'none' || cs.visibility === 'hidden' || parseFloat(cs.opacity) < 0.1) {
        return false;
      }
    }
    return true;
  }

  function hasNearbyVeloqBrand(targetEl) {
    const r = targetEl.getBoundingClientRect();
    if (r.width === 0 && r.height === 0) return false;
    const existing = document.querySelectorAll('.veloq-brand-wrap, .veloq-rail-logo');
    for (let i = 0; i < existing.length; i++) {
      const other = existing[i];
      if (other === targetEl || other.contains(targetEl) || targetEl.contains(other)) continue;
      if (!isElementActuallyVisible(other)) continue;
      const o = other.getBoundingClientRect();
      if (Math.abs(o.top - r.top) < 44 && Math.abs(o.left - r.left) < 165) {
        return true;
      }
    }
    return false;
  }

  function markAiSidebarDrawers() {
    const vw = window.innerWidth || 1280;
    const vh = window.innerHeight || 720;
    document.querySelectorAll('.veloq-ai-drawer').forEach((old) => {
      const r = old.getBoundingClientRect();
      if (r.width < 160 || r.width > Math.min(400, vw * 0.42) || r.height < vh * 0.45 || r.left > 48 || r.left < -420) {
        old.classList.remove('veloq-ai-drawer');
        old.style.removeProperty('background-color');
      }
    });
    const anchors = new Set();
    document.querySelectorAll(
      '[aria-label="Close sidebar"], [aria-label="New thread"], [aria-label="AI Mode history"]'
    ).forEach((el) => anchors.add(el));
    document.querySelectorAll('a, button, span').forEach((el) => {
      if (el.childNodes.length === 1 && el.firstChild.nodeType === 3) {
        if ((el.firstChild.nodeValue || '').trim() === 'New thread') anchors.add(el);
      }
    });
    anchors.forEach((anchor) => {
      const ar = anchor.getBoundingClientRect();
      if (ar.width === 0 || ar.height === 0 || ar.left > 340) return;
      let cur = anchor.parentElement;
      let best = null;
      for (let depth = 0; cur && cur !== document.body && depth < 12; depth++) {
        const r = cur.getBoundingClientRect();
        if (r.left >= -40 && r.left <= 48 && r.width >= 180 && r.width <= Math.min(400, vw * 0.42) && r.height >= vh * 0.45) {
          best = cur;
        }
        if (r.width > vw * 0.48) break;
        cur = cur.parentElement;
      }
      if (best) best.classList.add('veloq-ai-drawer');
    });
  }

  function syncAiModeSurfacesAndInk() {
    if (!document.body) return;
    markAiSidebarDrawers();
    const vw = window.innerWidth || 1280;
    const vh = window.innerHeight || 720;
    const tag = (T.isDark ? 'd10_' : 'l10_') + themeRev;

    const all = document.body.getElementsByTagName('*');
    for (let i = 0; i < all.length; i++) {
      const el = all[i];
      const tn = el.tagName;
      if (tn === 'SCRIPT' || tn === 'STYLE' || tn === 'LINK' || tn === 'META' ||
          tn === 'NOSCRIPT' || tn === 'PATH' || tn === 'G' || tn === 'DEFS' ||
          tn === 'CIRCLE' || tn === 'RECT' || tn === 'LINE' || tn === 'IMG' || tn === 'VIDEO') {
        continue;
      }
      if (el.id === 'veloq-page-backdrop' || el.id === 'veloq-page-veil') continue;
      if (el.classList.contains('veloq-brand-ai-tag') || el.classList.contains('veloq-brand-wrap')) continue;
      if (el.dataset.veloqT === tag) continue;

      const rect = el.getBoundingClientRect();
      if (rect.width === 0 || rect.height === 0) continue;
      const cs = getComputedStyle(el);
      if (cs.display === 'none' || cs.visibility === 'hidden' || cs.opacity === '0') continue;
      el.dataset.veloqT = tag;

      // Strip dark/light gradient fade curtains (e.g. black fog above "Ask anything")
      const bgImg = cs.backgroundImage || '';
      if (bgImg && bgImg !== 'none' && bgImg.includes('gradient')) {
        const hasNeutralStop = /rgba?\(\s*(?:[0-4]?\d|2[2-5]\d)\s*,\s*(?:[0-4]?\d|2[2-5]\d)\s*,\s*(?:[0-5]?\d|2[2-5]\d)/.test(bgImg);
        if (hasNeutralStop) {
          el.style.setProperty('background-image', 'none', 'important');
          el.style.setProperty('background-color', 'transparent', 'important');
        }
      }

      // Protect open AI Mode History Sidebar drawer so underlying chat text NEVER bleeds through
      const isDrawerEl = el.classList.contains('veloq-ai-drawer');
      const isNarrowLeftRail =
        !isDrawerEl &&
        !el.closest('.veloq-ai-drawer') &&
        rect.left < 24 && rect.width <= 84 && rect.height > vh * 0.35 &&
        !el.querySelector('[aria-label="Close sidebar"]');
      if (isDrawerEl) {
        el.style.setProperty('background-color', T.drawerBg, 'important');
      } else if (isNarrowLeftRail) {
        el.style.setProperty('background-color', 'transparent', 'important');
        el.style.setProperty('backdrop-filter', 'none', 'important');
        el.style.setProperty('-webkit-backdrop-filter', 'none', 'important');
        el.style.setProperty('border-color', 'transparent', 'important');
      } else {
        const bg = parseRgb(cs.backgroundColor);
        const bgLum = bg ? (0.299 * bg.r + 0.587 * bg.g + 0.114 * bg.b) : 0;
        const isBrightLightTint = T.isDark && bg && bg.a >= 0.25 && bgLum > 145;
        if (bg && bg.a >= 0.25 && (!isColoredAccentBg(bg) || isBrightLightTint)) {
          const lum = bgLum;
          const isNeutralDark = lum < 102;
          const isNeutralLight = T.isDark ? (lum > 148) : (lum > 175);
          if (isNeutralDark || isNeutralLight) {
            const isOuterCanvas = (rect.width > vw * 0.62 && rect.height > vh * 0.32) || (rect.width > vw * 0.36 && rect.height > vh * 0.45 && rect.left > 48);
            const isComposerOrDock = !!el.querySelector('textarea, input, [contenteditable="true"]') && rect.height < 240;
            const isExpandedSidebar =
              rect.left >= -40 && rect.left <= 48 &&
              rect.width >= 180 && rect.width <= Math.min(400, vw * 0.42) &&
              rect.height > vh * 0.45 &&
              (tn === 'NAV' || tn === 'ASIDE' || el.getAttribute('role') === 'navigation' ||
               !!el.querySelector('[aria-label="New thread"], [aria-label="Close sidebar"]'));
            if (isExpandedSidebar) el.classList.add('veloq-ai-drawer');
            const isStructuralPanel =
              isExpandedSidebar || tn === 'HEADER' || tn === 'FORM' ||
              el.getAttribute('role') === 'complementary' || el.getAttribute('role') === 'dialog' ||
              isComposerOrDock;
            const rad = parseFloat(cs.borderTopLeftRadius) || 0;
            const isInteractiveOrCard =
              tn === 'BUTTON' || tn === 'A' || el.getAttribute('role') === 'button' ||
              (rad >= 10 && rect.width < vw * 0.62 && rect.height < vh * 0.55);

            const rsoNode = document.querySelector('#rso');
            const isInlineAiBackdrop =
              (cs.position === 'fixed' || cs.position === 'absolute') &&
              rect.width > vw * 0.78 &&
              rect.height > vh * 0.78 &&
              !!document.querySelector('#rso .MjjYud') &&
              (!rsoNode || !el.contains(rsoNode));
            if (isInlineAiBackdrop) {
              el.style.setProperty('background-color', T.drawerBg, 'important');
            } else if (isOuterCanvas) {
              el.style.setProperty('background-color', 'transparent', 'important');
            } else if (rect.top <= 16 && rect.height >= 40 && rect.height <= 96 && rect.width > vw * 0.42 &&
                       (cs.position === 'fixed' || cs.position === 'sticky')) {
              el.style.setProperty('background-color', T.headerBg, 'important');
              el.style.setProperty('backdrop-filter', 'blur(18px) saturate(160%)', 'important');
              el.style.setProperty('-webkit-backdrop-filter', 'blur(18px) saturate(160%)', 'important');
              el.style.setProperty('border-bottom', '1px solid ' + T.cardBorder, 'important');
            } else if (isComposerOrDock || isStructuralPanel) {
              // Never apply backdrop-filter to containers that wrap position:fixed docks (breaks fixed layout & causes Ask anything overlap!)
              el.style.setProperty('background-color', isExpandedSidebar ? T.drawerBg : (isComposerOrDock ? T.searchInputBg : T.aiPanelBg), 'important');
              el.style.setProperty('border-color', T.cardBorder, 'important');
              if (isComposerOrDock && cs.position !== 'static') {
                el.style.setProperty('backdrop-filter', 'blur(16px) saturate(160%)', 'important');
                el.style.setProperty('-webkit-backdrop-filter', 'blur(16px) saturate(160%)', 'important');
              }
            } else if (isInteractiveOrCard) {
              const isPill = rect.height < 64 && rect.width < 520;
              el.style.setProperty('background-color', isPill ? T.aiBubbleBg : T.aiPanelBg, 'important');
              el.style.setProperty('border-color', T.cardBorder, 'important');
            } else if ((!T.isDark && isNeutralDark) || (T.isDark && isNeutralLight)) {
              el.style.setProperty('background-color', 'transparent', 'important');
            } else if (T.isDark && isNeutralDark && lum < 96) {
              el.style.setProperty('background-color', 'transparent', 'important');
            }
          }
        }
      }

      if (tn === 'TEXTAREA' || tn === 'INPUT' || el.getAttribute('contenteditable') === 'true' || el.getAttribute('role') === 'textbox') {
        el.style.setProperty('color', T.textMain, 'important');
        el.style.setProperty('background-color', 'transparent', 'important');
        let p = el.parentElement;
        for (let up = 0; p && up < 5; up++, p = p.parentElement) {
          const pr = p.getBoundingClientRect();
          if (pr.height > 32 && pr.height < 230 && pr.width > 180) {
            const pbg = parseRgb(getComputedStyle(p).backgroundColor);
            if (pbg && pbg.a >= 0.2) {
              const plum = 0.299 * pbg.r + 0.587 * pbg.g + 0.114 * pbg.b;
              if ((T.isDark && plum > 130) || (!T.isDark && plum < 110)) {
                p.style.setProperty('background-color', T.aiPanelBg, 'important');
                p.style.setProperty('border-color', T.cardBorder, 'important');
              }
            }
          }
        }
      }

      if (!hasAccentAncestor(el)) {
        const col = parseRgb(cs.color);
        if (col) {
          const sat = Math.max(col.r, col.g, col.b) - Math.min(col.r, col.g, col.b);
          const lum = 0.299 * col.r + 0.587 * col.g + 0.114 * col.b;
          if (sat <= 55) {
            if ((!T.isDark && lum > 145) || (T.isDark && lum < 140)) {
              el.style.setProperty('color', T.textMain, 'important');
            }
          } else if (T.isDark && lum < 120) {
            el.style.setProperty('color', (col.r > 80 && col.b > 110) ? '#c4b5fd' : '#8ab4f8', 'important');
          }
        }
      }

      if (tn === 'SVG' && !hasAccentAncestor(el)) {
        if (rect.width > 0 && rect.width <= 42 && rect.height <= 42) {
          const col = parseRgb(cs.color) || parseRgb(cs.fill);
          if (col) {
            const sat = Math.max(col.r, col.g, col.b) - Math.min(col.r, col.g, col.b);
            const lum = 0.299 * col.r + 0.587 * col.g + 0.114 * col.b;
            if (sat <= 42 && ((!T.isDark && lum > 145) || (T.isDark && lum < 135))) {
              el.style.setProperty('color', T.iconInk, 'important');
              // Recolor child paths/strokes individually instead of filling <svg> root backdrop
              el.querySelectorAll('path, circle, rect, line, polyline, polygon').forEach((p) => {
                const attrFill = (p.getAttribute('fill') || '').trim().toLowerCase();
                const pcs = getComputedStyle(p);
                const cFill = (pcs.fill || '').toLowerCase();
                const cStroke = (pcs.stroke || '').toLowerCase();
                const hasVisibleFill = attrFill !== 'none' && cFill !== 'none' && cFill !== 'transparent' && !cFill.startsWith('rgba(0, 0, 0, 0)');
                const hasVisibleStroke = cStroke && cStroke !== 'none' && cStroke !== 'transparent' && !cStroke.startsWith('rgba(0, 0, 0, 0)');
                if (hasVisibleFill) {
                  const pr = p.getBoundingClientRect();
                  const isFullBackdrop = (p.tagName.toLowerCase() === 'rect' || p.tagName.toLowerCase() === 'circle') &&
                                         pr.width >= rect.width * 0.9 && pr.height >= rect.height * 0.9;
                  if (!isFullBackdrop) {
                    const fc = parseRgb(cFill);
                    if (fc) {
                      const fsat = Math.max(fc.r, fc.g, fc.b) - Math.min(fc.r, fc.g, fc.b);
                      const flum = 0.299 * fc.r + 0.587 * fc.g + 0.114 * fc.b;
                      if (fsat <= 42 && ((!T.isDark && flum > 145) || (T.isDark && flum < 135))) {
                        p.style.setProperty('fill', T.iconInk, 'important');
                      }
                    }
                  }
                }
                if (hasVisibleStroke) {
                  const sc = parseRgb(cStroke);
                  if (sc) {
                    const ssat = Math.max(sc.r, sc.g, sc.b) - Math.min(sc.r, sc.g, sc.b);
                    const slum = 0.299 * sc.r + 0.587 * sc.g + 0.114 * sc.b;
                    if (ssat <= 42 && ((!T.isDark && slum > 145) || (T.isDark && slum < 135))) {
                      p.style.setProperty('stroke', T.iconInk, 'important');
                    }
                  }
                }
              });
            }
          }
        }
      }
    }
  }

  function fixSignInButtons() {
    const btns = document.querySelectorAll(
      'a[href*="ServiceLogin"], a[aria-label="Sign in"], button[aria-label="Sign in"], a.gb_Ua, a.gb_Va, a.gb_Za, a.gb_0a, a, button'
    );
    for (let i = 0; i < btns.length; i++) {
      const b = btns[i];
      const href = b.getAttribute('href') || '';
      const aria = (b.getAttribute('aria-label') || '').trim();
      const txt = (b.textContent || '').trim();
      const isSignIn =
        href.includes('ServiceLogin') ||
        aria === 'Sign in' ||
        (txt === 'Sign in' && b.getBoundingClientRect().width > 40 && b.getBoundingClientRect().width < 180);
      if (!isSignIn) continue;
      const bg = parseRgb(getComputedStyle(b).backgroundColor);
      let ink = T.textMain;
      if (bg && bg.a >= 0.35) {
        const lum = 0.299 * bg.r + 0.587 * bg.g + 0.114 * bg.b;
        ink = lum > 145 ? '#0f172a' : '#ffffff';
      }
      b.style.setProperty('color', ink, 'important');
      b.querySelectorAll('span, div').forEach((ch) => {
        ch.style.setProperty('color', ink, 'important');
      });
    }
  }

  function styleAiSidebarsAndRail() {
    if (!document.body) return;
    const hasSidebarControls = !!document.querySelector(
      '[aria-label="Open sidebar"], [aria-label="Close sidebar"], [aria-label="New thread"], [aria-label="AI Mode history"]'
    );
    if (!hasSidebarControls) return;
    markAiSidebarDrawers();

    const vw = window.innerWidth || 1280;
    const vh = window.innerHeight || 720;

    // 1) Style every open AI sidebar drawer cleanly on BOTH Search and AI Mode (fixes Guest pitch-black sidebar!)
    document.querySelectorAll('.veloq-ai-drawer').forEach((drawer) => {
      drawer.style.setProperty('background-color', T.drawerBg, 'important');
      drawer.style.setProperty('border-right', '1px solid ' + T.cardBorder, 'important');
      drawer.style.setProperty('color', T.textMain, 'important');
      const kids = drawer.getElementsByTagName('*');
      for (let i = 0; i < kids.length; i++) {
        const el = kids[i];
        const tn = el.tagName;
        if (tn === 'SCRIPT' || tn === 'STYLE' || tn === 'IMG' || tn === 'VIDEO') continue;
        if (el.closest('.veloq-brand-wrap, [href*="ServiceLogin"], [aria-label="Sign in"]')) continue;
        const cs = getComputedStyle(el);
        const bg = parseRgb(cs.backgroundColor);
        if (bg && bg.a >= 0.25 && !isColoredAccentBg(bg)) {
          const lum = 0.299 * bg.r + 0.587 * bg.g + 0.114 * bg.b;
          if ((!T.isDark && lum < 115) || (T.isDark && lum > 155)) {
            const r = el.getBoundingClientRect();
            const isBtn = tn === 'BUTTON' || tn === 'A' || el.getAttribute('role') === 'button';
            el.style.setProperty('background-color', (isBtn && r.height < 56) ? T.aiBubbleBg : 'transparent', 'important');
          }
        }
        const col = parseRgb(cs.color);
        if (col) {
          const sat = Math.max(col.r, col.g, col.b) - Math.min(col.r, col.g, col.b);
          const lum = 0.299 * col.r + 0.587 * col.g + 0.114 * col.b;
          if (sat <= 48 && ((!T.isDark && lum > 140) || (T.isDark && lum < 140))) {
            el.style.setProperty('color', T.textMain, 'important');
          }
        }
        if (tn === 'SVG') {
          el.style.setProperty('color', T.iconInk, 'important');
          el.querySelectorAll('path, circle, rect, line, polyline, polygon').forEach((sh) => {
            const pcs = getComputedStyle(sh);
            const f = parseRgb(pcs.fill);
            if (f && f.a > 0.1) {
              const flum = 0.299 * f.r + 0.587 * f.g + 0.114 * f.b;
              const fsat = Math.max(f.r, f.g, f.b) - Math.min(f.r, f.g, f.b);
              if (fsat <= 45 && ((!T.isDark && flum > 140) || (T.isDark && flum < 135))) {
                sh.style.setProperty('fill', T.iconInk, 'important');
              }
            }
          });
        }
      }
    });

    // 2) Keep collapsed narrow left rail transparent on BOTH Search and AI Mode (kills Guest left black strip!)
    const railAnchors = document.querySelectorAll('[aria-label="Open sidebar"], [aria-label="New thread"]');
    railAnchors.forEach((a) => {
      if (a.closest('.veloq-ai-drawer')) return;
      let cur = a;
      for (let d = 0; cur && cur !== document.body && d < 8; d++, cur = cur.parentElement) {
        if (cur.classList.contains('veloq-ai-drawer')) break;
        const r = cur.getBoundingClientRect();
        if (r.left < 24 && r.width > 0 && r.width <= 84 && r.height > vh * 0.35 && !cur.querySelector('[aria-label="Close sidebar"]')) {
          cur.style.setProperty('background-color', 'transparent', 'important');
          cur.style.setProperty('border-color', 'transparent', 'important');
          cur.style.setProperty('box-shadow', 'none', 'important');
        }
      }
    });
  }

  function fixDarkIconButtons() {
    if (!document.body || T.isDark) return;
    // In Light Mode (especially Guest Profile when Windows is Dark), Google can serve dark charcoal
    // circular icon buttons (+, copy, thumbs up/down, share). Convert them cleanly to Light Frost pills.
    const candidates = document.querySelectorAll(
      'button, [role="button"], button > span, button > div, [role="button"] > span, [role="button"] > div'
    );
    for (let i = 0; i < candidates.length; i++) {
      const el = candidates[i];
      if (el.closest('.veloq-brand-wrap, #searchform, .RNNXgb, [href*="ServiceLogin"], [aria-label="Sign in"]')) continue;
      const r = el.getBoundingClientRect();
      if (r.width < 18 || r.width > 88 || r.height < 18 || r.height > 64) continue;
      const cs = getComputedStyle(el);
      const bg = parseRgb(cs.backgroundColor);
      if (bg && bg.a >= 0.25 && !isColoredAccentBg(bg)) {
        const lum = 0.299 * bg.r + 0.587 * bg.g + 0.114 * bg.b;
        if (lum < 108) {
          el.classList.add('veloq-light-icon-btn');
          el.style.setProperty('background-color', T.aiBubbleBg, 'important');
          el.style.setProperty('color', T.iconInk, 'important');
          el.style.setProperty('border-color', T.cardBorder, 'important');
          el.querySelectorAll('svg').forEach((s) => {
            s.style.setProperty('color', T.iconInk, 'important');
            s.querySelectorAll('path, circle, rect, line, polyline, polygon').forEach((sh) => {
              const af = (sh.getAttribute('fill') || '').toLowerCase();
              const scs = getComputedStyle(sh);
              const fc = parseRgb(scs.fill);
              if (af !== 'none' && fc && fc.a > 0.1) {
                const fl = 0.299 * fc.r + 0.587 * fc.g + 0.114 * fc.b;
                if (fl > 135) sh.style.setProperty('fill', T.iconInk, 'important');
              }
            });
          });
        }
      }
    }
  }

  function alignVeloqLogos() {
    if (!document.body) return;
    const aiMode = isAiModeNow();
    // Find ANY visible top-left sidebar/menu toggle button geometrically (even if Google renames aria-label)
    let sbRect = null;
    if (aiMode) {
      let maxBtnRight = 0;
      document.querySelectorAll('button, [role="button"]').forEach((btn) => {
        if (btn.closest('.veloq-brand-wrap, .veloq-ai-drawer')) return;
        if (!isElementActuallyVisible(btn)) return;
        const r = btn.getBoundingClientRect();
        if (r.top >= 0 && r.top < 96 && r.left >= 0 && r.left < 110 &&
            r.width >= 18 && r.width <= 64 && r.height >= 18 && r.height <= 64) {
          if (r.right > maxBtnRight) {
            maxBtnRight = r.right;
            sbRect = r;
          }
        }
      });
    }
    const searchBox = !aiMode ? document.querySelector('#searchform .RNNXgb, .RNNXgb') : null;
    const boxRect = (searchBox && isElementActuallyVisible(searchBox)) ? searchBox.getBoundingClientRect() : null;

    document.querySelectorAll('.veloq-brand-wrap').forEach((logo) => {
      if (logo.closest('.veloq-ai-drawer')) {
        if (logo.dataset.veloqShift) {
          logo.style.removeProperty('margin-left');
          delete logo.dataset.veloqShift;
        }
        logo.classList.remove('veloq-brand-compact-icon', 'veloq-brand-hidden-narrow');
        return;
      }
      if (location.pathname === '/' || location.pathname.startsWith('/webhp')) return;

      // Reset transient adjustments to measure true natural geometry
      if (logo.dataset.veloqShift) {
        logo.style.removeProperty('margin-left');
        logo.style.removeProperty('transform');
        delete logo.dataset.veloqShift;
      }
      logo.classList.remove('veloq-brand-compact-icon', 'veloq-brand-hidden-narrow');

      let lr = logo.getBoundingClientRect();
      if (lr.width === 0 || lr.height === 0 || lr.top > 120) return;

      // 1) AI Mode: physically push Veloq logo clear of top-left sidebar toggle (◧) with translateX
      if (sbRect && sbRect.left < 120 && Math.abs((lr.top + lr.bottom) / 2 - (sbRect.top + sbRect.bottom) / 2) < 44 && lr.left < sbRect.right + 16) {
        const shift = Math.ceil(sbRect.right + 18 - lr.left);
        logo.style.setProperty('transform', 'translateX(' + shift + 'px)', 'important');
        logo.dataset.veloqShift = '1';
        lr = logo.getBoundingClientRect();
      }

      // 2) Search Header (Guest / narrow): never let Veloq clip off the left edge ("eloq")
      if (!aiMode && lr.left < 8) {
        const curMl = parseFloat(getComputedStyle(logo).marginLeft) || 0;
        const add = Math.ceil(12 - lr.left);
        logo.style.setProperty('margin-left', (curMl + add) + 'px', 'important');
        logo.dataset.veloqShift = '1';
        lr = logo.getBoundingClientRect();
      }

      // 3) Resized / Narrow window: never let Veloq overlap the Search input box ("hello")
      if (!aiMode && boxRect && Math.abs(lr.top - boxRect.top) < 46 && lr.right > boxRect.left - 8) {
        logo.classList.add('veloq-brand-compact-icon');
        lr = logo.getBoundingClientRect();
        if (lr.right > boxRect.left - 4) {
          logo.classList.add('veloq-brand-hidden-narrow');
        }
      }
    });
  }

  function styleSearchAiOverviewAndInk() {
    if (!document.body) return;
    const tag = (T.isDark ? 'sd19_' : 'sl19_') + themeRev;

    // 1) Tag Show-More / Show-Less buttons & their fade curtain FIRST (prevents text overlap behind Show more)
    const btns = document.querySelectorAll('button, [role="button"], a');
    for (let i = 0; i < btns.length; i++) {
      const b = btns[i];
      const t = (b.textContent || '').trim();
      if (/^show\s+(more|less)$/i.test(t) && !b.closest('#rso > .MjjYud a[href^="http"]')) {
        b.classList.add('veloq-showmore-btn');
        let p = b.parentElement;
        for (let up = 0; p && up < 5 && p !== document.body; up++, p = p.parentElement) {
          if (p.classList.contains('veloq-ai-overview-card') || p.id === 'rcnt' || p.id === 'rso') break;
          const pcs = getComputedStyle(p);
          const pr = p.getBoundingClientRect();
          const hasGrad = !!(pcs.backgroundImage && pcs.backgroundImage.includes('gradient'));
          const isAbsOverlay = pcs.position === 'absolute' && pr.height > 20 && pr.height < 195;
          const isNegOverlap = (parseFloat(pcs.marginTop) || 0) < -4 && pr.height > 20 && pr.height < 195;
          const isWrapBar = up >= 1 && pr.width > 240 && pr.height >= 28 && pr.height <= 155;
          if (hasGrad || isAbsOverlay || isNegOverlap || isWrapBar) {
            p.classList.add('veloq-showmore-curtain');
            p.style.removeProperty('background-image');
            p.style.removeProperty('background-color');
          }
          if (p.previousElementSibling) {
            const prev = p.previousElementSibling;
            const pcs2 = getComputedStyle(prev);
            const pr2 = prev.getBoundingClientRect();
            if (pcs2.backgroundImage && pcs2.backgroundImage.includes('gradient') && pr2.height < 180) {
              prev.classList.add('veloq-showmore-curtain');
              prev.style.removeProperty('background-image');
              prev.style.removeProperty('background-color');
            }
          }
        }
      }
    }

    // 2) Style Veloq AI Overview card internals (preserving .veloq-showmore-curtain)
    const headings = document.querySelectorAll('strong, span, h1, h2, div[role="heading"]');
    for (let i = 0; i < headings.length; i++) {
      const h = headings[i];
      const txt = (h.textContent || '').trim();
      if (txt !== 'Veloq AI Overview' && txt !== 'AI Overview') continue;
      let card = h.closest('.M8OgIe, [data-attrid="wa:/description"], [data-mg-cp]') || h.parentElement;
      while (card && card.parentElement && card.parentElement.id !== 'rcnt' &&
             card.parentElement.id !== 'center_col' && card.parentElement.id !== 'rso' &&
             card.parentElement.id !== 'main' && !card.classList.contains('M8OgIe')) {
        const pr = card.parentElement.getBoundingClientRect();
        if (pr.width > window.innerWidth * 0.92 && pr.height > 900) break;
        card = card.parentElement;
      }
      if (card) {
        card.classList.add('veloq-ai-overview-card');
        const inner = card.getElementsByTagName('*');
        for (let j = 0; j < inner.length; j++) {
          const el = inner[j];
          const tn = el.tagName;
          if (tn === 'SCRIPT' || tn === 'STYLE' || tn === 'PATH' || tn === 'G' ||
              tn === 'CIRCLE' || tn === 'RECT' || tn === 'IMG' || tn === 'VIDEO') {
            continue;
          }
          if (el.classList.contains('veloq-showmore-btn') || el.classList.contains('veloq-showmore-curtain')) continue;
          if (el.dataset.veloqAioChild === tag) continue;

          const cs = getComputedStyle(el);
          if (cs.display === 'none' || cs.visibility === 'hidden') continue;
          el.dataset.veloqAioChild = tag;

          const bgImg = cs.backgroundImage || '';
          if (bgImg && bgImg !== 'none' && bgImg.includes('gradient') && !el.querySelector('.veloq-showmore-btn')) {
            el.style.setProperty('background-image', 'none', 'important');
            el.style.setProperty('background-color', 'transparent', 'important');
          }

          const bg = parseRgb(cs.backgroundColor);
          if (bg && bg.a >= 0.25 && !isColoredAccentBg(bg)) {
            const lum = 0.299 * bg.r + 0.587 * bg.g + 0.114 * bg.b;
            const rect = el.getBoundingClientRect();
            const rad = parseFloat(cs.borderTopLeftRadius) || 0;
            const hasInput = !!el.querySelector('textarea, input, [contenteditable="true"]');
            const isComposerBox = hasInput && rect.width > 180 && rect.height > 36 && rect.height < 220;
            const isCitationCard = !hasInput && rad >= 10 && rect.width > 110 && rect.width < 360 && rect.height > 54 && rect.height < 260;
            const isSmallChip = !hasInput && (tn === 'A' || tn === 'BUTTON' || el.getAttribute('role') === 'button') && rect.height < 52;

            if (isComposerBox) {
              el.classList.add('veloq-aio-composer');
            } else if (isCitationCard) {
              el.classList.add('veloq-aio-subcard');
            } else if (isSmallChip) {
              el.style.setProperty('background-color', T.aiBubbleBg, 'important');
              el.style.setProperty('color', T.textMain, 'important');
              el.style.setProperty('border-color', T.cardBorder, 'important');
            } else if (lum < 95 || lum > 220) {
              el.style.setProperty('background-color', 'transparent', 'important');
            }
          }

          const col = parseRgb(cs.color);
          if (col && !hasAccentAncestor(el)) {
            const sat = Math.max(col.r, col.g, col.b) - Math.min(col.r, col.g, col.b);
            const lum = 0.299 * col.r + 0.587 * col.g + 0.114 * col.b;
            if (sat <= 42 && ((!T.isDark && lum > 145) || (T.isDark && lum < 115))) {
              el.style.setProperty('color', T.textMain, 'important');
            }
          }
        }
      }
      break;
    }

    // 2.5) Catch floating bottom "Ask anything" composer rendered OUTSIDE AI Overview card (Guest/Search bleed fix!)
    const askInputs = document.querySelectorAll('textarea, input[type="text"], input[type="search"], [contenteditable="true"], [role="textbox"]');
    for (let i = 0; i < askInputs.length; i++) {
      const inp = askInputs[i];
      if (inp.closest('#searchform, .RNNXgb, form[action="/search"]')) continue;
      const ir = inp.getBoundingClientRect();
      if (ir.width < 120 || ir.height < 16) continue;
      let box = inp.parentElement;
      let composerBox = null;
      for (let up = 0; box && up < 8 && box !== document.body; up++, box = box.parentElement) {
        const br = box.getBoundingClientRect();
        const bcs = getComputedStyle(box);
        const brad = parseFloat(bcs.borderTopLeftRadius) || 0;
        if (br.width >= 260 && br.width <= window.innerWidth * 0.88 && br.height >= 44 && br.height <= 230) {
          if (brad >= 12 || !composerBox) composerBox = box;
        }
        if ((bcs.position === 'fixed' || bcs.position === 'sticky') &&
            br.height >= 64 && br.height <= 260 && br.bottom > window.innerHeight * 0.65) {
          box.classList.add('veloq-aio-dock-shell');
        }
      }
      if (composerBox) {
        composerBox.classList.add('veloq-aio-composer');
      }
    }

    // 3) Deterministic high-contrast ink & chip cleanup
    {
      const nodes = document.querySelectorAll('#rcnt p, #rcnt span, #rcnt li, #rcnt h1, #rcnt h2, #rcnt h3, #rcnt strong, #rcnt b, #rcnt em, #rcnt a, #rcnt cite, #rcnt div, #hdtb a, #hdtb span, #appbar span, #appbar div, .VwiC3b, .YmvwI');
      for (let i = 0; i < nodes.length; i++) {
        const el = nodes[i];
        if (el.dataset.veloqInk === tag || hasAccentAncestor(el)) continue;
        if (el.classList.contains('veloq-showmore-curtain')) continue;
        if (el.closest('[href*="ServiceLogin"], [aria-label="Sign in"]')) continue;
        const cs = getComputedStyle(el);
        const col = parseRgb(cs.color);
        if (col) {
          const sat = Math.max(col.r, col.g, col.b) - Math.min(col.r, col.g, col.b);
          const lum = 0.299 * col.r + 0.587 * col.g + 0.114 * col.b;
          if (sat <= 55) {
            if ((!T.isDark && lum > 145) || (T.isDark && lum < 140)) {
              el.dataset.veloqInk = tag;
              el.style.setProperty('color', T.textMain, 'important');
            }
          } else if (T.isDark && lum < 120) {
            el.dataset.veloqInk = tag;
            el.style.setProperty('color', (col.r > 80 && col.b > 110) ? '#c4b5fd' : '#8ab4f8', 'important');
          }
        }
        if (T.isDark) {
          const bgImg = cs.backgroundImage || '';
          if (bgImg && bgImg !== 'none' && bgImg.includes('gradient') &&
              !el.querySelector('.veloq-showmore-btn') &&
              /rgba?\(\s*2[0-5]\d\s*,\s*2[0-5]\d\s*,\s*2[0-5]\d/.test(bgImg)) {
            el.style.setProperty('background-image', 'none', 'important');
            el.style.setProperty('background-color', 'transparent', 'important');
          }
          const bg = parseRgb(cs.backgroundColor);
          if (bg && bg.a >= 0.25 && !isColoredAccentBg(bg)) {
            const blum = 0.299 * bg.r + 0.587 * bg.g + 0.114 * bg.b;
            if (blum > 175) {
              const r = el.getBoundingClientRect();
              const isSmall = r.height > 18 && r.height < 64 && r.width < 520;
              el.style.setProperty('background-color', isSmall ? T.cardBg : 'transparent', 'important');
              if (isSmall) el.style.setProperty('border-color', T.cardBorder, 'important');
            }
          }
        } else {
          // Light Mode (Frost / Velvet / Guest / Crystal Light): neutralize ANY dark Google #202124/#303134 cards & pills
          const bg = parseRgb(cs.backgroundColor);
          if (bg && bg.a >= 0.3 && !isColoredAccentBg(bg)) {
            const blum = 0.299 * bg.r + 0.587 * bg.g + 0.114 * bg.b;
            if (blum < 118) {
              const r = el.getBoundingClientRect();
              const inMediaOverlay = !!el.closest('g-img, .uhHOwf, .rIRoqf, .ivg-i') && r.width < 90 && r.height < 34;
              if (!inMediaOverlay && r.width >= 60 && r.height >= 24) {
                const rad = parseFloat(cs.borderTopLeftRadius) || 0;
                const isBtnLike = el.tagName === 'BUTTON' || el.tagName === 'A' ||
                                  el.getAttribute('role') === 'button' ||
                                  (r.height <= 56 && r.width <= 520 && rad >= 12);
                const isCardLike = r.width >= 130 && r.height >= 36 && r.width < window.innerWidth * 0.85;
                if (isBtnLike) {
                  el.style.setProperty('background-color', T.aiBubbleBg, 'important');
                  el.style.setProperty('color', '#0f172a', 'important');
                  el.style.setProperty('border', '1px solid ' + T.cardBorder, 'important');
                } else if (isCardLike) {
                  el.style.setProperty('background-color', T.cardBg, 'important');
                  el.style.setProperty('color', '#0f172a', 'important');
                  el.style.setProperty('border-color', T.cardBorder, 'important');
                } else {
                  el.style.setProperty('background-color', 'transparent', 'important');
                }
              }
            }
          }
        }
      }
      const chips = document.querySelectorAll('#botstuff a, #rso a[role="button"], #rso button, #rcnt button, #rcnt [role="button"], .k8XOCe');
      for (let i = 0; i < chips.length; i++) {
        const el = chips[i];
        if (el.dataset.veloqBg === tag || el.classList.contains('veloq-showmore-btn') || el.classList.contains('veloq-showmore-curtain')) continue;
        if (el.closest('[href*="ServiceLogin"], [aria-label="Sign in"]')) continue;
        const bg = parseRgb(getComputedStyle(el).backgroundColor);
        if (!bg || bg.a < 0.3 || isColoredAccentBg(bg)) continue;
        const lum = 0.299 * bg.r + 0.587 * bg.g + 0.114 * bg.b;
        if ((!T.isDark && lum < 95) || (T.isDark && lum > 165)) {
          el.dataset.veloqBg = tag;
          el.style.setProperty('background-color', T.cardBg, 'important');
          el.style.setProperty('color', T.textMain, 'important');
          el.style.setProperty('border', '1px solid ' + T.cardBorder, 'important');
        }
      }
    }
  }
  function cleanGooglePagination() {
    const tables = document.querySelectorAll('table');
    tables.forEach((tbl) => {
      if (!tbl.querySelector('a[href*="start="], a[aria-label^="Page "]')) return;
      tbl.classList.add('veloq-pager-table');

      if (!tbl.previousElementSibling || !tbl.previousElementSibling.classList.contains('veloq-pager-brand')) {
        const badge = document.createElement('div');
        badge.className = 'veloq-pager-brand';
        const img = document.createElement('img');
        img.src = VELOQ_REAL_LOGO;
        img.alt = 'Veloq';
        const lbl = document.createElement('span');
        lbl.textContent = 'Veloq Search';
        badge.append(img, lbl);
        if (tbl.parentElement) tbl.parentElement.insertBefore(badge, tbl);
      }

      tbl.querySelectorAll('td').forEach((td) => {
        const txt = (td.textContent || '').trim();
        if (!txt) {
          td.classList.add('veloq-hidden-google-sprite');
          return;
        }
        td.querySelectorAll('span, div, svg, img, i').forEach((el) => {
          if (el.classList.contains('veloq-hidden-google-sprite')) return;
          const tn = el.tagName;
          const ownText = (el.textContent || '').trim();
          if (tn === 'SVG' || tn === 'IMG') {
            el.classList.add('veloq-hidden-google-sprite');
            return;
          }
          if (!ownText) {
            el.classList.add('veloq-hidden-google-sprite');
            return;
          }
          const cs = getComputedStyle(el);
          const hasBgImg = cs.backgroundImage && cs.backgroundImage !== 'none';
          const hasMask = (cs.maskImage && cs.maskImage !== 'none') ||
                          (cs.webkitMaskImage && cs.webkitMaskImage !== 'none');
          if (hasBgImg || hasMask) {
            el.style.setProperty('background-image', 'none', 'important');
            el.style.setProperty('-webkit-mask-image', 'none', 'important');
            el.style.setProperty('mask-image', 'none', 'important');
          }
        });
      });
    });
  }

  let lastAiModeState = null;
  function applyBranding() {
    detectInitialGooglePolarity();
    const aiMode = isAiModeNow();
    if (lastAiModeState !== null && lastAiModeState !== aiMode) {
      themeRev++;
      document.querySelectorAll('.veloq-ai-drawer').forEach((d) => {
        d.classList.remove('veloq-ai-drawer');
        d.style.removeProperty('background-color');
      });
    }
    lastAiModeState = aiMode;
    document.documentElement.classList.toggle('veloq-ai-mode', aiMode);
    injectOrUpdateStyle();
    syncWallpaperBackdrop();
    setFavicon();

    if (document.title && /Google/i.test(document.title)) {
      document.title = document.title
        .replace(/Google\s*Search/gi, aiMode ? 'Veloq AI' : 'Veloq Search')
        .replace(/Google/gi, 'Veloq');
    }

    if (aiMode) markAiSidebarDrawers();
    const logoTargets = document.querySelectorAll(
      '#logo, a#logo, .logo a, a[title="Go to Google Home"], a[aria-label="Go to Google Home"], a[aria-label="Google"], a[title="Google"], img[alt="Google"]'
    );
    logoTargets.forEach((el) => {
      const key = aiMode ? 'v10-ai' : 'v10-std';
      if (el.dataset.veloqLogoDone === key) return;
      if (el.closest('#rso, .RNNXgb, .veloq-brand-wrap')) return;
      const rect = el.getBoundingClientRect();
      if (rect.width < 16 || rect.height < 12) return;
      const inDrawer = !!el.closest('.veloq-ai-drawer, nav, aside, [role="navigation"]');
      if (!inDrawer && hasNearbyVeloqBrand(el)) {
        el.dataset.veloqLogoDone = key;
        el.classList.add('veloq-dup-logo-hidden');
        return;
      }
      if (el.tagName === 'IMG') {
        const wrap = document.createElement('span');
        wrap.className = 'veloq-brand-wrap';
        wrap.dataset.veloqLogoDone = key;
        wrap.appendChild(makeVeloqLogoNodes(aiMode, false));
        el.replaceWith(wrap);
        return;
      }
      el.dataset.veloqLogoDone = key;
      el.setAttribute('title', aiMode ? 'Veloq AI' : 'Veloq Search');
      el.setAttribute('aria-label', aiMode ? 'Veloq AI' : 'Veloq Search');
      el.textContent = '';
      if (aiMode && rect.width > 0 && rect.width < 52 && rect.left < 72) {
        el.classList.add('veloq-rail-logo');
        const img = document.createElement('img');
        img.className = 'veloq-brand-img-sm';
        img.src = VELOQ_REAL_LOGO;
        img.alt = 'Veloq';
        el.appendChild(img);
      } else {
        el.classList.add('veloq-brand-wrap');
        el.appendChild(makeVeloqLogoNodes(aiMode, false));
      }
    });

    if (aiMode) {
      markAiSidebarDrawers();
    }
    const drawerSvgSel = aiMode
      ? '.veloq-ai-drawer svg, nav svg, aside svg, [role="navigation"] svg'
      : '.veloq-ai-drawer svg';
    document.querySelectorAll(drawerSvgSel).forEach((svg) => {
      if (svg.closest('.veloq-brand-wrap, #hdtb, #rso, .RNNXgb')) return;
      const btn = svg.closest('button, [role="button"]');
      if (btn) {
        const bl = ((btn.getAttribute('aria-label') || '') + ' ' + (btn.textContent || '')).toLowerCase();
        if (/close|new thread|history|menu|sidebar|send|attach|mic|voice|lens|share|copy|thumb|sign in/.test(bl)) return;
      }
      const r = svg.getBoundingClientRect();
      if (r.top < 120 && r.left < 320 && r.width >= 44 && r.width <= 165 && r.height >= 14 && r.height <= 54) {
        const wrap = document.createElement('span');
        wrap.className = 'veloq-brand-wrap';
        wrap.appendChild(makeVeloqLogoNodes(true, false));
        svg.replaceWith(wrap);
      }
    });
    document.querySelectorAll('img[alt="Google"], img[alt*="Google" i][src*="googlelogo" i], img[src*="googlelogo" i]').forEach((imgEl) => {
      if (imgEl.closest('#rso, .veloq-brand-wrap')) return;
      const r = imgEl.getBoundingClientRect();
      if (r.width < 36 || r.height < 12) return;
      if (r.top < 140 || imgEl.closest('.veloq-ai-drawer, header, nav, aside, [role="navigation"], [role="dialog"]')) {
        const wrap = document.createElement('span');
        wrap.className = 'veloq-brand-wrap';
        wrap.appendChild(makeVeloqLogoNodes(aiMode, false));
        imgEl.replaceWith(wrap);
      }
    });

    document.querySelectorAll('svg').forEach((svg) => {
      const res = checkGoogleBrandSvg(svg);
      if (res !== 'match') return;
      const inDrawer = !!svg.closest('.veloq-ai-drawer, nav, aside, [role="navigation"]');
      if (!inDrawer && hasNearbyVeloqBrand(svg)) {
        svg.dataset.veloqChecked = 'v10';
        svg.classList.add('veloq-dup-logo-hidden');
        return;
      }
      const rect = svg.getBoundingClientRect();
      const inLeftRail = aiMode && rect.left < 72 && rect.width <= 44;
      const isWideWordmark = !inLeftRail && (rect.width > 54 || (svg.getAttribute('width') && Number(svg.getAttribute('width')) > 54));
      if (isWideWordmark) {
        const wrap = document.createElement('span');
        wrap.className = 'veloq-brand-wrap';
        wrap.appendChild(makeVeloqLogoNodes(aiMode, false));
        svg.replaceWith(wrap);
      } else {
        const img = document.createElement('img');
        img.className = 'veloq-brand-img-sm veloq-rail-logo';
        img.src = VELOQ_REAL_LOGO;
        img.alt = 'Veloq';
        svg.replaceWith(img);
      }
    });

    if (path === '/' || path.startsWith('/webhp')) {
      const bigLogo = document.querySelector('img[alt="Google"], svg.lnXdpd');
      if (bigLogo && !bigLogo.dataset.veloqBigDone) {
        bigLogo.dataset.veloqBigDone = '1';
        const wrap = document.createElement('div');
        wrap.className = 'veloq-brand-wrap';
        wrap.style.margin = '20px auto';
        wrap.appendChild(makeVeloqLogoNodes(false, true));
        bigLogo.replaceWith(wrap);
      }
    }

    const uiNodes = document.querySelectorAll('strong, span, h1, h2, div[role="heading"], a, button');
    for (let i = 0; i < uiNodes.length; i++) {
      const node = uiNodes[i];
      if (node.closest('#rso') && !node.closest('[data-attrid]') && node.textContent !== 'AI Overview') continue;
      if (node.childNodes.length === 1 && node.firstChild.nodeType === 3) {
        const raw = node.firstChild.nodeValue || '';
        const t = raw.trim();
        if (t === 'AI Overview') {
          node.firstChild.nodeValue = 'Veloq AI Overview';
        } else if (t === 'AI Mode') {
          node.firstChild.nodeValue = 'Veloq AI';
        } else if (t === 'Ask Google') {
          node.firstChild.nodeValue = 'Ask Veloq AI';
        } else if (/^Google\s+Search$/i.test(t)) {
          node.firstChild.nodeValue = 'Veloq Search';
        } else if (/Google\s+AI/i.test(raw)) {
          node.firstChild.nodeValue = raw.replace(/Google\s+AI/gi, 'Veloq AI');
        }
      }
    }

    if (aiMode) {
      syncAiModeSurfacesAndInk();
    } else {
      styleSearchAiOverviewAndInk();
    }
    // Permanently hide Google HaTS "Please help us improve Google" / "Show question" survey popup
    document.querySelectorAll('button, [role="button"], a').forEach((btn) => {
      const bt = (btn.textContent || '').trim();
      if (bt !== 'Show question') return;
      let box = btn.parentElement;
      for (let up = 0; box && box !== document.body && up < 8; up++, box = box.parentElement) {
        if (box.querySelector('#rso, form[role="search"]')) break;
        const br = box.getBoundingClientRect();
        const btxt = (box.textContent || '').toLowerCase();
        if (btxt.includes('improve google') && br.width >= 200 && br.width <= 720 && br.height >= 50 && br.height <= 360) {
          box.classList.add('veloq-google-survey-hidden');
          break;
        }
      }
    });

    styleAiSidebarsAndRail();
    fixDarkIconButtons();
    fixSignInButtons();
    alignVeloqLogos();
    cleanGooglePagination();

    if (document.readyState !== 'loading' && document.body) {
      const af = document.getElementById('veloq-antiflash');
      if (af) af.remove();
      if (document.documentElement && document.documentElement.getAttribute('data-veloq-ready') !== '1') {
        requestAnimationFrame(() => requestAnimationFrame(() => {
          if (document.documentElement) {
            document.documentElement.setAttribute('data-veloq-ready', '1');
          }
        }));
      }
    }
  }

  window.__veloqApplyAppearance = function(newApp) {
    if (!newApp) return;
    const key = [
      newApp.theme || '', newApp.wallpaperMode || '',
      newApp.accent || '', newApp.isDark ? '1' : '0',
      (newApp.wallpaperUrl || '').length
    ].join('|');
    if (key === lastAppKey) return;
    lastAppKey = key;
    window.__veloqAppearance = newApp;
    T = computePalette(newApp);
    themeRev++;
    scheduleApply(true);
  };

  function requestLiveThemeSync() {
    try {
      if (typeof window.veloqDispatch === 'function') {
        window.veloqDispatch('__sync_theme', '');
      }
    } catch {}
  }

  let obs = null;
  let applyTimer = 0;
  let isApplying = false;

  function runApplySafe() {
    if (isApplying) return;
    isApplying = true;
    try {
      if (obs) obs.disconnect();
      applyBranding();
    } catch {} finally {
      isApplying = false;
      try {
        if (obs) obs.observe(document.documentElement, OBS_OPTS);
      } catch {}
    }
  }

  function scheduleApply(immediate) {
    if (isApplying) return;
    if (immediate === true) {
      if (applyTimer) { clearTimeout(applyTimer); applyTimer = 0; }
      runApplySafe();
      return;
    }
    if (applyTimer) return;
    applyTimer = setTimeout(() => {
      applyTimer = 0;
      requestAnimationFrame(runApplySafe);
    }, 40);
  }

  const initApp = window.__veloqAppearance || {};
  lastAppKey = [
    initApp.theme || '', initApp.wallpaperMode || '',
    initApp.accent || '', initApp.isDark ? '1' : '0',
    (initApp.wallpaperUrl || '').length
  ].join('|');
  T = computePalette(initApp);

  function ensureFreshAiSearchSurface() {
    try {
      if (location.pathname !== '/search') return;
      const sp = new URLSearchParams(location.search);
      const q = (sp.get('q') || '').trim();
      if (!q || sp.has('udm') || sp.has('tbm') || sp.has('start') || sp.has('tbs')) return;
      if (!document.getElementById('hdtb')) return;
      const hasAiTab = !!document.querySelector('#hdtb a[href*="udm=50"], [role="navigation"] a[href*="udm=50"]');
      const hasAio = !!document.querySelector('.M8OgIe, .veloq-ai-overview-card');
      if (hasAiTab || hasAio) return;
      const nav = (performance.getEntriesByType && performance.getEntriesByType('navigation')[0]) || null;
      const wasSpeculative = !!(nav && nav.activationStart > 0) || sp.has('pf') || sp.has('gs_lcrp') || sp.has('oq');
      if (!wasSpeculative) return;
      const key = 'veloq_ai_fresh_' + q.toLowerCase();
      if (sessionStorage.getItem(key) === '1') return;
      sessionStorage.setItem(key, '1');
      location.replace('https://' + location.host + '/search?q=' + encodeURIComponent(q));
    } catch {}
  }

  runApplySafe();
  if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', () => {
      scheduleApply(true);
      setTimeout(ensureFreshAiSearchSurface, 120);
    }, { once: true });
  } else {
    setTimeout(ensureFreshAiSearchSurface, 120);
  }
  window.addEventListener('load', () => {
    scheduleApply(true);
    ensureFreshAiSearchSurface();
  }, { once: true });
  let lastKnownHref = location.href;
  function handleRouteOrStateChange() {
    lastKnownHref = location.href;
    themeRev++;
    document.querySelectorAll('.veloq-ai-drawer').forEach((d) => {
      d.classList.remove('veloq-ai-drawer');
      d.style.removeProperty('background-color');
    });
    requestLiveThemeSync();
    scheduleApply(true);
    setTimeout(() => scheduleApply(false), 160);
    setTimeout(() => scheduleApply(false), 480);
  }
  window.addEventListener('popstate', handleRouteOrStateChange);
  window.addEventListener('pageshow', (e) => {
    if (e.persisted || lastKnownHref !== location.href) {
      handleRouteOrStateChange();
    } else {
      requestLiveThemeSync();
      scheduleApply(false);
    }
  });
  let resizeTimer = 0;
  window.addEventListener('resize', () => {
    clearTimeout(resizeTimer);
    resizeTimer = setTimeout(() => {
      alignVeloqLogos();
      scheduleApply(false);
    }, 80);
  }, { passive: true });
  setInterval(() => {
    if (document.visibilityState !== 'visible') return;
    if (location.href !== lastKnownHref) {
      handleRouteOrStateChange();
    } else {
      alignVeloqLogos();
      fixSignInButtons();
      if (!T.isDark) fixDarkIconButtons();
    }
  }, 600);
  window.addEventListener('focus', requestLiveThemeSync);
  document.addEventListener('visibilitychange', () => {
    if (document.visibilityState === 'visible') requestLiveThemeSync();
  });
  try {
    window.matchMedia('(prefers-color-scheme: dark)').addEventListener('change', requestLiveThemeSync);
  } catch {}
  const OBS_OPTS = {
    childList: true,
    subtree: true,
    attributes: true,
    attributeFilter: ['aria-hidden', 'aria-expanded', 'hidden']
  };
  function clearVeloqCacheTree(node) {
    if (!node || node.nodeType !== 1) return;
    delete node.dataset.veloqT;
    delete node.dataset.veloqInk;
    delete node.dataset.veloqAioChild;
    delete node.dataset.veloqBg;
    if (node.querySelectorAll) {
      const kids = node.querySelectorAll('[data-veloq-t], [data-veloq-ink], [data-veloq-aio-child], [data-veloq-bg]');
      for (let k = 0; k < kids.length && k < 160; k++) {
        delete kids[k].dataset.veloqT;
        delete kids[k].dataset.veloqInk;
        delete kids[k].dataset.veloqAioChild;
        delete kids[k].dataset.veloqBg;
      }
    }
  }
  document.addEventListener('click', () => {
    scheduleApply(false);
    setTimeout(() => scheduleApply(false), 220);
    setTimeout(() => scheduleApply(false), 480);
  }, true);
  document.addEventListener('transitionend', () => scheduleApply(false), { passive: true, capture: true });
  document.addEventListener('pointerover', (e) => {
    const t = e.target;
    if (t && t.closest && t.closest('[aria-label*="sidebar" i], [aria-label*="history" i], nav, aside')) {
      scheduleApply(false);
    }
  }, { passive: true, capture: true });
  obs = new MutationObserver((mutations) => {
    if (isApplying) return;
    let dirty = false;
    for (let i = 0; i < mutations.length; i++) {
      const m = mutations[i];
      if (m.type === 'attributes' || (m.addedNodes && m.addedNodes.length > 0)) {
        clearVeloqCacheTree(m.target);
        dirty = true;
      }
    }
    if (dirty) scheduleApply(false);
  });
  obs.observe(document.documentElement, OBS_OPTS);
})();
)VELOQ";
}  // namespace veloq

#endif  // CHROME_RENDERER_VELOQ_INTERACTIONS_VELOQ_RUNTIME_SCRIPTS_H_