(function(window) {
  'use strict';

  const SVG_NS = 'http://www.w3.org/2000/svg';

  const ICONS = {
    search: [['circle', {cx: 11, cy: 11, r: 7}], ['path', {d: 'M20 20l-3.8-3.8'}]],
    shield: [['path', {d: 'M12 2l7 3v6c0 5-3.2 9.4-7 11-3.8-1.6-7-6-7-11V5l7-3z'}], ['path', {d: 'M9 12l2 2 4-4'}]],
    zap: [['path', {d: 'M13 2L4 14h7l-1 8 9-12h-7l1-8z'}]],
    sparkles: [['path', {d: 'M12 3l1.9 5.1L19 10l-5.1 1.9L12 17l-1.9-5.1L5 10l5.1-1.9L12 3z'}], ['path', {d: 'M19 3l.7 1.8L21.5 5.5l-1.8.7L19 8l-.7-1.8-1.8-.7 1.8-.7L19 3z'}]],
    plus: [['path', {d: 'M12 5v14M5 12h14'}]],
    x: [['path', {d: 'M18 6L6 18M6 6l12 12'}]],
    trash: [['path', {d: 'M3 6h18M8 6V4h8v2M6 6l1 14h10l1-14'}]],
    folder: [['path', {d: 'M3 7a2 2 0 012-2h4l2 2h8a2 2 0 012 2v8a2 2 0 01-2 2H5a2 2 0 01-2-2V7z'}]],
    download: [['path', {d: 'M12 3v12m0 0l-4-4m4 4l4-4M4 19h16'}]],
    history: [['path', {d: 'M3 12a9 9 0 103-6.7L3 8'}], ['path', {d: 'M3 3v5h5M12 7v5l3 2'}]],
    camera: [['path', {d: 'M4 8h3l2-2h6l2 2h3a2 2 0 012 2v8a2 2 0 01-2 2H4a2 2 0 01-2-2v-8a2 2 0 012-2z'}], ['circle', {cx: 12, cy: 14, r: 3.5}]],
    split: [['rect', {x: 3, y: 4, width: 18, height: 16, rx: 2}], ['path', {d: 'M12 4v16'}]],
    layers: [['path', {d: 'M12 3l9 5-9 5-9-5 9-5z'}], ['path', {d: 'M3 13l9 5 9-5'}], ['path', {d: 'M3 17l9 5 9-5'}]],
    clipboard: [['rect', {x: 6, y: 4, width: 12, height: 16, rx: 2}], ['path', {d: 'M9 4V3h6v1'}]],
    copy: [['rect', {x: 9, y: 9, width: 11, height: 11, rx: 2}], ['path', {d: 'M5 15H4a2 2 0 01-2-2V4a2 2 0 012-2h9a2 2 0 012 2v1'}]],
    pin: [['path', {d: 'M12 17v5M9 4h6l1 6 3 2v2H5v-2l3-2 1-6z'}]],
    settings: [['circle', {cx: 12, cy: 12, r: 3}], ['path', {d: 'M19.4 15a1.6 1.6 0 00.3 1.8l.1.1a2 2 0 01-2.8 2.8l-.1-.1a1.6 1.6 0 00-1.8-.3 1.6 1.6 0 00-1 1.5V21a2 2 0 01-4 0v-.2a1.6 1.6 0 00-1-1.5 1.6 1.6 0 00-1.8.3l-.1.1a2 2 0 01-2.8-2.8l.1-.1a1.6 1.6 0 00.3-1.8 1.6 1.6 0 00-1.5-1H3a2 2 0 010-4h.2a1.6 1.6 0 001.5-1 1.6 1.6 0 00-.3-1.8l-.1-.1a2 2 0 012.8-2.8l.1.1a1.6 1.6 0 001.8.3h.1a1.6 1.6 0 001-1.5V3a2 2 0 014 0v.2a1.6 1.6 0 001 1.5 1.6 1.6 0 001.8-.3l.1-.1a2 2 0 012.8 2.8l-.1.1a1.6 1.6 0 00-.3 1.8v.1a1.6 1.6 0 001.5 1H21a2 2 0 010 4h-.2a1.6 1.6 0 00-1.4 1z'}]],
    refresh: [['path', {d: 'M20 11a8 8 0 10-2.3 5.7M20 4v7h-7'}]],
    sun: [['circle', {cx: 12, cy: 12, r: 4}], ['path', {d: 'M12 2v2M12 20v2M4.9 4.9l1.4 1.4M17.7 17.7l1.4 1.4M2 12h2M20 12h2M4.9 19.1l1.4-1.4M17.7 6.3l1.4-1.4'}]],
    moon: [['path', {d: 'M20 14.5A8 8 0 119.5 4a6.5 6.5 0 0010.5 10.5z'}]],
    send: [['path', {d: 'M22 2L11 13'}], ['path', {d: 'M22 2l-7 20-4-9-9-4 20-7z'}]],
    globe: [['circle', {cx: 12, cy: 12, r: 9}], ['path', {d: 'M3 12h18M12 3a14 14 0 010 18M12 3a14 14 0 000 18'}]],
    bookmark: [['path', {d: 'M6 4h12v17l-6-4-6 4V4z'}]],
    tab: [['rect', {x: 3, y: 5, width: 18, height: 14, rx: 2}], ['path', {d: 'M3 10h18'}]],
    play: [['polygon', {points: '6,4 20,12 6,20'}]],
    pause: [['rect', {x: 6, y: 4, width: 4, height: 16}], ['rect', {x: 14, y: 4, width: 4, height: 16}]],
    external: [['path', {d: 'M14 3h7v7M10 14L21 3M21 14v5a2 2 0 01-2 2H5a2 2 0 01-2-2V5a2 2 0 012-2h5'}]],
    command: [['path', {d: 'M18 3a3 3 0 00-3 3v12a3 3 0 003 3 3 3 0 003-3 3 3 0 00-3-3H6a3 3 0 00-3 3 3 3 0 003 3 3 3 0 003-3V6a3 3 0 00-3-3 3 3 0 00-3 3 3 3 0 003 3h12a3 3 0 003-3 3 3 0 00-3-3z'}]],
    scan: [['path', {d: 'M4 8V5a1 1 0 011-1h3M16 4h3a1 1 0 011 1v3M20 16v3a1 1 0 01-1 1h-3M8 20H5a1 1 0 01-1-1v-3M7 12h10'}]],
    news: [['rect', {x: 3, y: 4, width: 18, height: 16, rx: 2}], ['path', {d: 'M7 8h10M7 12h6M7 16h8'}]]
  };

  function el(tag, attrs = {}, children = []) {
    const node = document.createElement(tag);
    for (const [k, v] of Object.entries(attrs || {})) {
      if (v === null || v === undefined || v === false) continue;
      if (k === 'class') node.className = v;
      else if (k === 'text') node.textContent = String(v);
      else if (k === 'style' && typeof v === 'object') Object.assign(node.style, v);
      else if (k.startsWith('on') && typeof v === 'function') node.addEventListener(k.slice(2).toLowerCase(), v);
      else if (k === 'dataset' && typeof v === 'object') Object.assign(node.dataset, v);
      else if (k in node && k !== 'list') node[k] = v;
      else node.setAttribute(k, String(v));
    }
    const arr = Array.isArray(children) ? children : [children];
    for (const c of arr) {
      if (c === null || c === undefined || c === false) continue;
      node.appendChild(typeof c === 'string' || typeof c === 'number' ? document.createTextNode(String(c)) : c);
    }
    return node;
  }

  function icon(name, className = 'icon') {
    const svg = document.createElementNS(SVG_NS, 'svg');
    svg.setAttribute('viewBox', '0 0 24 24');
    svg.setAttribute('fill', 'none');
    svg.setAttribute('stroke', 'currentColor');
    svg.setAttribute('stroke-width', '2');
    svg.setAttribute('stroke-linecap', 'round');
    svg.setAttribute('stroke-linejoin', 'round');
    svg.setAttribute('class', className);
    const shapes = ICONS[name] || ICONS.globe;
    for (const [sTag, sAttrs] of shapes) {
      const sh = document.createElementNS(SVG_NS, sTag);
      for (const [ak, av] of Object.entries(sAttrs)) sh.setAttribute(ak, String(av));
      svg.appendChild(sh);
    }
    return svg;
  }

  const BRANDS = [
    { match: /youtube\.com|youtu\.be/i, bg: 'linear-gradient(135deg,#ff0033,#cc0000)', label: 'YT', glyph: 'play' },
    { match: /gemini\.google/i, bg: 'linear-gradient(135deg,#38bdf8,#6366f1,#ec4899)', label: 'G', glyph: 'sparkles' },
    { match: /github\.com/i, bg: 'linear-gradient(135deg,#334155,#0f172a)', label: 'GH' },
    { match: /instagram\.com/i, bg: 'linear-gradient(135deg,#f59e0b,#ec4899,#8b5cf6)', label: 'IG' },
    { match: /chatgpt\.com|openai\.com/i, bg: 'linear-gradient(135deg,#10b981,#047857)', label: 'AI', glyph: 'sparkles' },
    { match: /reddit\.com/i, bg: 'linear-gradient(135deg,#ff6b35,#ea580c)', label: 'R' },
    { match: /wikipedia\.org/i, bg: 'linear-gradient(135deg,#64748b,#334155)', label: 'W' },
    { match: /google\.com/i, bg: 'linear-gradient(135deg,#3b82f6,#10b981,#f59e0b)', label: 'G' },
    { match: /whatsapp\.com/i, bg: 'linear-gradient(135deg,#22c55e,#15803d)', label: 'WA' },
    { match: /amazon\./i, bg: 'linear-gradient(135deg,#f59e0b,#d97706)', label: 'A' },
    { match: /netflix\.com/i, bg: 'linear-gradient(135deg,#ef4444,#991b1b)', label: 'N' },
    { match: /x\.com|twitter\.com/i, bg: 'linear-gradient(135deg,#1e293b,#020617)', label: 'X' },
    { match: /linkedin\.com/i, bg: 'linear-gradient(135deg,#0284c7,#1d4ed8)', label: 'in' },
    { match: /perplexity\.ai/i, bg: 'linear-gradient(135deg,#06b6d4,#0f766e)', label: 'P' },
  ];

  const PALETTE = [
    'linear-gradient(135deg,#3b82f6,#6366f1)',
    'linear-gradient(135deg,#ec4899,#f43f5e)',
    'linear-gradient(135deg,#10b981,#06b6d4)',
    'linear-gradient(135deg,#f59e0b,#ef4444)',
    'linear-gradient(135deg,#8b5cf6,#ec4899)',
    'linear-gradient(135deg,#0ea5e9,#2563eb)',
  ];

  function hashColor(str) {
    let h = 0;
    for (let i = 0; i < str.length; i++) h = (h * 31 + str.charCodeAt(i)) | 0;
    return PALETTE[Math.abs(h) % PALETTE.length];
  }

  function brandBadge(url, title, size = 44) {
    const u = String(url || '');
    const found = BRANDS.find(b => b.match.test(u));
    const box = el('div', {
      class: 'brand-tile-icon',
      style: {
        width: size + 'px',
        height: size + 'px',
        borderRadius: Math.round(size * 0.28) + 'px',
        background: found ? found.bg : hashColor(u || title || 'V'),
        color: '#ffffff',
        display: 'grid',
        placeItems: 'center',
        fontWeight: '800',
        fontSize: Math.round(size * 0.36) + 'px',
        letterSpacing: '-0.02em',
        boxShadow: '0 6px 16px rgba(15,23,42,0.16)',
        flexShrink: '0'
      }
    });
    if (found && found.glyph) {
      box.appendChild(icon(found.glyph, 'icon icon-lg'));
    } else {
      const ch = found ? found.label : ((title || hostOf(u) || 'V').trim().slice(0, 2).toUpperCase());
      box.textContent = ch;
    }
    return box;
  }

  function hostOf(url) {
    try { return new URL(url).hostname.replace(/^www\./, ''); }
    catch { return String(url || ''); }
  }

  function formatBytes(bytes) {
    const b = Number(bytes || 0);
    if (b < 1024) return b + ' B';
    if (b < 1024 * 1024) return (b / 1024).toFixed(1) + ' KB';
    if (b < 1024 * 1024 * 1024) return (b / (1024 * 1024)).toFixed(1) + ' MB';
    return (b / (1024 * 1024 * 1024)).toFixed(2) + ' GB';
  }

  function timeAgo(ts) {
    if (!ts) return '';
    const diff = Math.max(0, Date.now() - Number(ts));
    const mins = Math.floor(diff / 60000);
    if (mins < 1) return 'Just now';
    if (mins < 60) return mins + 'm ago';
    const hrs = Math.floor(mins / 60);
    if (hrs < 24) return hrs + 'h ago';
    return Math.floor(hrs / 24) + 'd ago';
  }

  function toast(message) {
    const host = document.getElementById('toast-host');
    if (!host) return;
    const node = el('div', { class: 'toast' }, [icon('sparkles'), el('span', { text: message })]);
    host.appendChild(node);
    setTimeout(() => node.remove(), 2600);
  }

  const THEMES = ['frost', 'obsidian', 'velvet', 'crystal'];
  const THEME_META = [
    {
      id: 'frost',
      label: 'Pure Frost',
      short: 'Frost',
      desc: 'Crisp airy white glass (Default)',
      preview: 'linear-gradient(135deg, #ffffff 0%, #dbeafe 55%, #e0f2fe 100%)'
    },
    {
      id: 'obsidian',
      label: 'Obsidian',
      short: 'Obsidian',
      desc: 'Deep velvet black with platinum rim',
      preview: 'linear-gradient(135deg, #06080d 0%, #161d2e 65%, #38bdf8 100%)'
    },
    {
      id: 'velvet',
      label: 'Velvet Mist',
      short: 'Velvet',
      desc: 'Soft pastel aurora glass blend',
      preview: 'linear-gradient(135deg, #e9d5ff 0%, #fde68a 52%, #bae6fd 100%)'
    },
    {
      id: 'crystal',
      label: 'Crystal Glass',
      short: 'Crystal',
      desc: 'Smoky translucent desktop glass',
      preview: 'linear-gradient(135deg, rgba(148,163,184,0.65) 0%, rgba(71,85,105,0.85) 55%, rgba(203,213,225,0.75) 100%)'
    }
  ];

  function normalizeTheme(name) {
    if (name === 'crystal') return 'crystal';
    if (name === 'obsidian' || name === 'onyx' || name === 'ocean' || name === 'dark' || name === 'midnight') return 'obsidian';
    if (name === 'velvet' || name === 'aurora' || name === 'sunset') return 'velvet';
    return 'frost';
  }

  function applyTheme(name, persist = false) {
    const valid = normalizeTheme(name);
    document.documentElement.setAttribute('data-theme', valid);
    if (persist) {
      try { localStorage.setItem('veloq_theme', valid); } catch {}
    }
    const meta = THEME_META.find(m => m.id === valid) || THEME_META[0];
    document.querySelectorAll('.veloq-theme-label').forEach(n => { n.textContent = 'Theme · ' + meta.short; });
    document.querySelectorAll('.veloq-theme-orb').forEach(n => { n.style.background = meta.preview; });
    document.querySelectorAll('.veloq-theme-opt').forEach(b => {
      b.classList.toggle('active', b.dataset.themeId === valid);
    });
    return valid;
  }

  let themeRevision = 0;

  function initTheme() {
    const revision = themeRevision;
    let saved = 'frost';
    try {
      const local = localStorage.getItem('veloq_theme');
      if (local) saved = normalizeTheme(local);
      if (saved === 'crystal') {
        const cDark = localStorage.getItem('veloq_crystal_dark');
        if (cDark !== null) {
          document.documentElement.setAttribute('data-wall-dark', cDark);
        }
      }
    } catch {}
    applyTheme(saved, false);

    // Live cross-tab theme sync whenever theme changes in another open Veloq tab
    if (!window.__veloqStorageThemeBound) {
      window.__veloqStorageThemeBound = true;
      window.addEventListener('storage', (ev) => {
        if (ev.key === 'veloq_theme' && ev.newValue) {
          const next = normalizeTheme(ev.newValue);
          applyTheme(next, false);
          if (next === 'crystal') {
            const cDark = localStorage.getItem('veloq_crystal_dark');
            if (cDark !== null) {
              document.documentElement.setAttribute('data-wall-dark', cDark);
            }
          } else {
            document.documentElement.removeAttribute('data-wall-dark');
          }
          window.dispatchEvent(new CustomEvent('veloq:theme-changed', { detail: { theme: next, fromStorage: true } }));
        } else if (ev.key === 'veloq_crystal_dark' && ev.newValue !== null) {
          if (document.documentElement.getAttribute('data-theme') === 'crystal') {
            document.documentElement.setAttribute('data-wall-dark', ev.newValue);
          }
        }
      });
    }

    window.VeloqBridge.prefs.get().then((prefs) => {
      if (revision !== themeRevision) return;
      const effective = (prefs && prefs.theme) ? normalizeTheme(prefs.theme) : saved;
      applyTheme(effective, true);
      if (effective === 'crystal') {
        const cDark = (prefs && prefs.wallpaper_is_dark)
          ? (prefs.wallpaper_is_dark === '1' || prefs.wallpaper_is_dark === 'true' ? '1' : '0')
          : localStorage.getItem('veloq_crystal_dark');
        if (cDark !== null) {
          document.documentElement.setAttribute('data-wall-dark', cDark);
        }
      }
      // Sync native ThemeService ONLY once per browser session (never overwrite Crystal on new tabs!)
      try {
        const wallMode = (prefs && prefs.wallpaper_mode) || localStorage.getItem('veloq_wallpaper') || 'theme';
        if (!localStorage.getItem('veloq_boot_synced_v2') && wallMode === 'theme') {
          localStorage.setItem('veloq_boot_synced_v2', '1');
          const payload = { theme: effective, wallpaper_mode: 'theme' };
          if (effective === 'crystal') {
            const cDark = localStorage.getItem('veloq_crystal_dark');
            if (cDark !== null) payload.wallpaper_is_dark = cDark;
          }
          window.VeloqBridge.prefs.set(payload).catch(() => {});
        }
      } catch {}
    }).catch(() => {});
  }

  async function saveTheme(name) {
    ++themeRevision;
    const valid = applyTheme(name, true);
    try { localStorage.setItem('veloq_wallpaper', 'theme'); } catch {}
    document.documentElement.style.removeProperty('--accent');
    document.documentElement.style.removeProperty('--accent-2');
    document.documentElement.style.removeProperty('--accent-soft');
    document.documentElement.style.removeProperty('--border-strong');
    window.dispatchEvent(new CustomEvent('veloq:theme-changed', { detail: { theme: valid } }));
    try {
      await window.VeloqBridge.prefs.set({ theme: valid, wallpaper_mode: 'theme', wallpaper_accent: '' });
    } catch {}
  }

  function buildThemeSwitcher() {
    const wrap = el('div', { class: 'veloq-theme-wrap' });
    const cur = normalizeTheme(document.documentElement.getAttribute('data-theme'));
    const curMeta = THEME_META.find(m => m.id === cur) || THEME_META[0];

    const orb = el('span', { class: 'veloq-theme-orb', style: { background: curMeta.preview } });
    const label = el('span', { class: 'veloq-theme-label', text: 'Theme · ' + curMeta.short });
    const caret = el('span', { text: '▾', style: { fontSize: '11px', opacity: '0.75' } });

    const popover = el('div', { class: 'veloq-theme-popover hidden' }, [
      el('div', { class: 'veloq-theme-pop-head' }, [
        el('strong', { text: 'Veloq Appearance' }),
        el('span', { text: 'Live color across tabs, settings & pages' })
      ]),
      ...THEME_META.map(m => el('button', {
        class: 'veloq-theme-opt' + (m.id === cur ? ' active' : ''),
        type: 'button',
        dataset: { themeId: m.id },
        onClick: (e) => {
          e.preventDefault();
          e.stopPropagation();
          saveTheme(m.id);
          popover.classList.add('hidden');
        }
      }, [
        el('span', { class: 'veloq-theme-swatch', style: { background: m.preview } }),
        el('div', { class: 'veloq-theme-opt-text' }, [
          el('strong', { text: m.label }),
          el('span', { text: m.desc })
        ])
      ]))
    ]);

    document.body.appendChild(popover);

    const trigger = el('button', {
      class: 'veloq-theme-trigger',
      type: 'button',
      title: 'Change browser appearance',
      onClick: (e) => {
        e.preventDefault();
        e.stopPropagation();
        const isHidden = popover.classList.contains('hidden');
        if (isHidden) {
          const rect = trigger.getBoundingClientRect();
          popover.style.top = (rect.bottom + 10) + 'px';
          popover.style.right = Math.max(12, Math.round(window.innerWidth - rect.right)) + 'px';
          popover.classList.remove('hidden');
        } else {
          popover.classList.add('hidden');
        }
      }
    }, [orb, label, caret]);

    document.addEventListener('click', (e) => {
      if (!popover.contains(e.target) && !trigger.contains(e.target)) {
        popover.classList.add('hidden');
      }
    });
    window.addEventListener('resize', () => popover.classList.add('hidden'));
    wrap.append(trigger);
    return wrap;
  }

  function toNavUrl(input, engine) {
    const q = String(input || '').trim();
    if (!q) return '';
    if (/^(https?|chrome|veloq|file|about):\/\//i.test(q)) return q;
    if (/^[^\s]+\.[a-z]{2,}(\/.*)?$/i.test(q) && !q.includes(' ')) return 'https://' + q;
    const enc = encodeURIComponent(q);
    switch (engine) {
      case 'aimode': return 'https://www.google.com/search?udm=50&q=' + enc;
      case 'youtube': return 'https://www.youtube.com/results?search_query=' + enc;
      case 'ddg': return 'https://duckduckgo.com/?q=' + enc;
      case 'perplexity': return 'https://www.perplexity.ai/search?q=' + enc;
      case 'wiki': return 'https://en.wikipedia.org/wiki/Special:Search?search=' + enc;
      default: return 'https://www.google.com/search?q=' + enc;
    }
  }

  window.VeloqUI = {
    el, icon, brandBadge, hostOf, formatBytes, timeAgo, toast,
    initTheme, applyTheme, saveTheme, buildThemeSwitcher, toNavUrl, hashColor
  };
})(window);
