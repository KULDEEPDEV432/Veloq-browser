(async function() {
  'use strict';
  const { el, icon, brandBadge, hostOf, formatBytes, timeAgo, toast, initTheme, buildThemeSwitcher, toNavUrl } = window.VeloqUI;
  const B = window.VeloqBridge;
  initTheme();

  /* ---------- State ---------- */
  const WALLPAPERS = [
    { id: 'theme', label: 'Theme Default', desc: 'Follows active Veloq theme (Frost / Obsidian / Velvet / Crystal)' },
    { id: 'photo', label: 'Custom Photo', desc: 'Any high-res JPG, PNG or WebP — auto-matches browser colors' },
    { id: 'animated', label: 'Animated Wallpaper', desc: 'Live MP4, WebM or GIF loop — auto-matches browser colors' }
  ];

  const ENGINES = [
    { id: 'veloq', label: 'Veloq' },
    { id: 'aimode', label: 'AI Mode' },
        { id: 'brave', label: 'Brave' },
    { id: 'youtube', label: 'YouTube' }
  ];

  const ENGINE_COLORS = {
    veloq: 'linear-gradient(135deg,#2563eb,#7c3aed)',
    aimode: 'linear-gradient(135deg,#2563eb,#7c3aed)',
    google: '#4285F4',
    brave: '#FB542B',
    youtube: '#FF0000'
  };

  const state = {
    engine: localStorage.getItem('veloq_engine') || 'veloq',
    wallpaper: localStorage.getItem('veloq_wallpaper') || 'theme',
    mode: localStorage.getItem('veloq_mode') || 'discover',
    category: 'discover',
    layout: 'full',
    shortcuts: (() => { try { return JSON.parse(localStorage.getItem('veloq_shortcuts_cache') || '[]'); } catch { return []; } })(),
    articles: [],
    recent: [],
    notes: localStorage.getItem('veloq_notes') || '',
    shield: { adsBlocked: 0, trackersBlocked: 0, bytesSaved: 0, shieldLevel: 1, safepayEnabled: false, mode: 'Auto' },
    perf: { workingSetMb: 0, openTabs: 1, sleepingTabs: 0, mode: 'auto' },
    weather: { tempC: '--', condition: 'Live weather', location: 'Veloq' },
    workspaces: []
  };

  /* ---------- Helpers ---------- */
  function greeting() {
    const h = new Date().getHours();
    if (h < 12) return 'Good morning';
    if (h < 17) return 'Good afternoon';
    return 'Good evening';
  }

  function formatClock() {
    return new Date().toLocaleTimeString([], { hour: '2-digit', minute: '2-digit' }) + '  ·  ' +
      new Date().toLocaleDateString([], { weekday: 'short', month: 'short', day: 'numeric' });
  }

    /* ---------- Zero-Crash IndexedDB + Auto Color Extraction Wallpaper Engine ---------- */
  let activeWallObjectUrl = null;

  function openWallpaperDb() {
    return new Promise((resolve, reject) => {
      const req = indexedDB.open('VeloqWallpaperDB', 1);
      req.onupgradeneeded = () => {
        if (!req.result.objectStoreNames.contains('media')) {
          req.result.createObjectStore('media');
        }
      };
      req.onsuccess = () => resolve(req.result);
      req.onerror = () => reject(req.error);
    });
  }

  async function saveWallpaperBlob(blob, mode) {
    const db = await openWallpaperDb();
    return new Promise((resolve, reject) => {
      const tx = db.transaction('media', 'readwrite');
      tx.objectStore('media').put({ blob, mode, mime: blob.type || '' }, 'active');
      tx.oncomplete = () => resolve(true);
      tx.onerror = () => reject(tx.error);
    });
  }

  async function loadWallpaperBlob() {
    try {
      const db = await openWallpaperDb();
      return await new Promise((resolve) => {
        const tx = db.transaction('media', 'readonly');
        const req = tx.objectStore('media').get('active');
        req.onsuccess = () => resolve(req.result || null);
        req.onerror = () => resolve(null);
      });
    } catch { return null; }
  }

  function extractAccentAndThumb(sourceEl, isVideo) {
    try {
      const w = isVideo ? (sourceEl.videoWidth || 640) : (sourceEl.naturalWidth || 640);
      const h = isVideo ? (sourceEl.videoHeight || 360) : (sourceEl.naturalHeight || 360);
      const c = document.createElement('canvas');
      c.width = 48;
      c.height = 48;
      const ctx = c.getContext('2d', { willReadFrequently: true });
      ctx.drawImage(sourceEl, 0, 0, 48, 48);
      const data = ctx.getImageData(0, 0, 48, 48).data;

      let sumR = 0, sumG = 0, sumB = 0, sumW = 0, lumSum = 0, count = 0;
      for (let i = 0; i < data.length; i += 4) {
        const r = data[i], g = data[i + 1], b = data[i + 2];
        const maxC = Math.max(r, g, b), minC = Math.min(r, g, b);
        const sat = maxC === 0 ? 0 : (maxC - minC) / maxC;
        const lum = 0.299 * r + 0.587 * g + 0.114 * b;
        lumSum += lum;
        count++;
        const weight = 0.25 + sat * sat * 3.5;
        sumR += r * weight;
        sumG += g * weight;
        sumB += b * weight;
        sumW += weight;
      }
      const avgLum = count ? lumSum / count : 200;
      const isDark = avgLum < 138;
      const r = Math.min(255, Math.max(0, Math.round(sumR / (sumW || 1))));
      const g = Math.min(255, Math.max(0, Math.round(sumG / (sumW || 1))));
      const b = Math.min(255, Math.max(0, Math.round(sumB / (sumW || 1))));
      const toHex = (n) => n.toString(16).padStart(2, '0');
      const hex = '#' + toHex(r) + toHex(g) + toHex(b);

      // Generate compressed HD JPEG thumbnail for Settings, Search & AI Mode sync
      const maxDim = 960;
      const scale = Math.min(1, maxDim / Math.max(w, h));
      const tw = Math.max(160, Math.round(w * scale));
      const th = Math.max(90, Math.round(h * scale));
      const tc = document.createElement('canvas');
      tc.width = tw;
      tc.height = th;
      tc.getContext('2d').drawImage(sourceEl, 0, 0, tw, th);
      const dataUrl = tc.toDataURL('image/jpeg', 0.72);
      const b64 = dataUrl.split(',')[1] || '';
      return { hex, isDark, dataUrl, b64 };
    } catch {
      return { hex: '#0078d4', isDark: false, dataUrl: '', b64: '' };
    }
  }

  function applyAdaptiveAccentCss(hex, isDark) {
    if (!hex) return;
    document.documentElement.setAttribute('data-custom-wall', '1');
    document.documentElement.setAttribute('data-wall-dark', isDark ? '1' : '0');
    document.documentElement.setAttribute('data-theme', isDark ? 'obsidian' : 'frost');
    document.documentElement.style.setProperty('--accent', hex);
    document.documentElement.style.setProperty('--border-strong', hex);
    document.documentElement.style.setProperty('--accent-soft', hex + '26');
  }

  function clearCustomWallpaperUi() {
    if (activeWallObjectUrl) {
      try { URL.revokeObjectURL(activeWallObjectUrl); } catch {}
      activeWallObjectUrl = null;
    }
    const wall = document.getElementById('veloq-wallpaper');
    if (wall) {
      wall.replaceChildren();
      wall.style.backgroundImage = '';
      wall.className = 'wallpaper theme';
    }
    document.documentElement.removeAttribute('data-custom-wall');
    document.documentElement.removeAttribute('data-wall-dark');
    document.documentElement.style.removeProperty('--accent');
    document.documentElement.style.removeProperty('--border-strong');
    document.documentElement.style.removeProperty('--accent-soft');
  }

  async function renderCustomWallpaperFromBlob(record, syncToBrowser = false) {
    const wall = document.getElementById('veloq-wallpaper');
    if (!wall || !record || !record.blob) return;
    if (activeWallObjectUrl) {
      try { URL.revokeObjectURL(activeWallObjectUrl); } catch {}
    }
    const objUrl = URL.createObjectURL(record.blob);
    activeWallObjectUrl = objUrl;
    const isVideo = /^video\//i.test(record.mime || record.blob.type || '');
    const isGif = /gif/i.test(record.mime || record.blob.type || '');

    wall.replaceChildren();
    wall.className = 'wallpaper custom ' + (record.mode === 'animated' ? 'custom-animated' : 'custom-photo');

    const finishSync = async (extracted) => {
      applyAdaptiveAccentCss(extracted.hex, extracted.isDark); updateThemePillForCustom(record.mode, extracted.hex);
      try {
        localStorage.setItem('veloq_wall_accent', extracted.hex);
        localStorage.setItem('veloq_wall_dark', extracted.isDark ? '1' : '0');
      } catch {}
      if (!syncToBrowser) return;

      let syncMediaUrl = extracted.dataUrl;
      // Preserve real animated GIF / compact video loop on Search & AI Mode if <= 1.2 MB
      if ((isGif || isVideo) && record.blob.size <= 1200 * 1024) {
        try {
          syncMediaUrl = await new Promise((res) => {
            const fr = new FileReader();
            fr.onload = () => res(String(fr.result || extracted.dataUrl));
            fr.onerror = () => res(extracted.dataUrl);
            fr.readAsDataURL(record.blob);
          });
        } catch {}
      }
      try {
        await B.prefs.set({
          wallpaper_mode: record.mode,
          wallpaper_accent: extracted.hex,
          wallpaper_is_dark: extracted.isDark ? '1' : '0',
          wallpaper_thumb_b64: extracted.b64,
          wallpaper_sync_url: syncMediaUrl
        });
      } catch {}
    };

    if (isVideo) {
      wall.style.backgroundImage = '';
      const vid = document.createElement('video');
      vid.id = 'veloq-wallpaper-video';
      vid.src = objUrl;
      vid.autoplay = true;
      vid.loop = true;
      vid.muted = true;
      vid.playsInline = true;
      vid.onloadeddata = () => {
        vid.play().catch(() => {});
        const extracted = extractAccentAndThumb(vid, true);
        finishSync(extracted);
      };
      wall.appendChild(vid);
    } else {
      wall.style.backgroundImage = 'url("' + objUrl + '")';
      {
        const oldP = wall.querySelector('#veloq-wall-photo');
        if (oldP) oldP.remove();
        const pImg = document.createElement('img');
        pImg.id = 'veloq-wall-photo';
        pImg.src = objUrl;
        pImg.alt = '';
        wall.appendChild(pImg);
      }
      const img = new Image();
      img.onload = () => {
        const extracted = extractAccentAndThumb(img, false);
        finishSync(extracted);
      };
      img.src = objUrl;
    }
  }

  function setWallpaper(id) {
    const normalized = (id === 'photo' || id === 'animated') ? id : 'theme';
    state.wallpaper = normalized;
    try { localStorage.setItem('veloq_wallpaper', normalized); } catch {}
    if (normalized === 'theme') {
      clearCustomWallpaperUi();
      const curTheme = localStorage.getItem('veloq_theme') || 'frost';
      document.documentElement.setAttribute('data-theme', curTheme);
      if (curTheme === 'crystal') { const cDark = localStorage.getItem('veloq_crystal_dark'); if (cDark !== null) document.documentElement.setAttribute('data-wall-dark', cDark); syncCrystalDesktopWallpaper(false); }
      return;
    }
    loadWallpaperBlob().then((rec) => {
      if (rec && rec.blob) {
        renderCustomWallpaperFromBlob(rec, false);
      } else {
        clearCustomWallpaperUi();
      }
    });
  }

  function updateThemePillForCustom(mode, hex) {
    const text = mode === 'animated' ? 'Theme · Live' : 'Theme · Photo';
    document.querySelectorAll('.veloq-theme-label').forEach(n => { n.textContent = text; });
    if (hex) {
      document.querySelectorAll('.veloq-theme-orb').forEach(n => { n.style.background = hex; });
    }
  }

  function syncCrystalDesktopWallpaper(pushToNative = true) {
    const img = new Image();
    img.onload = () => {
      const info = extractAccentAndThumb(img, false);
      document.documentElement.setAttribute('data-wall-dark', info.isDark ? '1' : '0'); try { localStorage.setItem('veloq_crystal_dark', info.isDark ? '1' : '0'); } catch {}
      if (pushToNative) {
        B.prefs.set({
          theme: 'crystal',
          wallpaper_mode: 'theme',
          wallpaper_accent: '',
          wallpaper_is_dark: info.isDark ? '1' : '0',
          wallpaper_thumb_b64: info.b64,
          wallpaper_sync_url: info.dataUrl
        }).catch(() => {});
      }
    };
    img.src = '/desktop-wallpaper.jpg?t=' + Date.now();
  }

  window.addEventListener('veloq:theme-changed', (ev) => {
    state.wallpaper = 'theme';
    clearCustomWallpaperUi();
    if (ev && ev.detail && ev.detail.theme === 'crystal') {
      syncCrystalDesktopWallpaper(!ev.detail.fromStorage);
    }
  });

  /* ---------- DOM ---------- */
  const app = document.getElementById('app');
  const root = el('div', { class: 'nt-wrap' });
  app.replaceChildren(root);

  /* Wallpaper layer (appended behind everything) */
  const wallpaper = el('div', { id: 'veloq-wallpaper', class: 'wallpaper ' + state.wallpaper });
  const overlay = el('div', { class: 'wallpaper-overlay' });
  document.body.insertAdjacentElement('afterbegin', wallpaper);
  document.body.insertAdjacentElement('afterbegin', overlay);

  /* Top bar elements */
  const weatherLabel = el('span', { text: 'Weather...' });
  const shieldLabel = el('span', { text: 'Shield: 0' });
  const perfLabel = el('span', { text: 'RAM: -- MB' });
  const wsLabel = el('span', { text: 'Workspaces' });

  const topbar = el('header', { class: 'nt-topbar' }, [
    el('div', { class: 'nt-brand-area' }, [
      el('img', { class: 'brand-mark-real', src: '/veloq_favicon.png', alt: 'Veloq', width: 36, height: 36 }),
      el('div', { class: 'nt-brand-text' }, [
        el('strong', { text: 'Veloq Browser' }),
        el('span', { text: greeting() })
      ])
    ]),
    el('div', { class: 'nt-pills' }, [
      buildThemeSwitcher(),
      el('button', { class: 'pill-btn', type: 'button', title: 'Wallpaper Switcher', onClick: openWallpaperModal }, [
        el('span', { class: 'pill-icon' }, [icon('globe')]),
        el('span', { text: 'Wallpaper' })
      ]),
      el('button', { id: 'veloq-mode-btn', class: 'pill-btn ' + (state.mode === 'zen' ? 'pill-active' : ''), type: 'button', title: 'Zen / Discover Mode', onClick: toggleMode }, [
        el('span', { class: 'pill-icon' }, [icon('sun')]),
        el('span', { id: 'veloq-mode-label', text: state.mode.charAt(0).toUpperCase() + state.mode.slice(1) })
      ]),
      el('button', { class: 'pill-btn', type: 'button', title: 'Shield Live Pill', onClick: openShieldModal }, [
        el('span', { class: 'dot' }), el('span', { class: 'icon icon-lg' }, [icon('shield')]), shieldLabel
      ]),
      el('button', { id: 'veloq-audio-btn', class: 'pill-btn', type: 'button', title: 'Audio Mixer', onClick: openAudioModal }, [
        el('span', { class: 'pill-icon' }, [icon('zap')]), el('span', { id: 'veloq-audio-label', text: 'Audio' })
      ]),
      el('button', { id: 'veloq-pomo-btn', class: 'pill-btn', type: 'button', title: 'Pomodoro', onClick: openPomodoroModal }, [
        el('span', { class: 'pill-icon' }, [icon('refresh')]), el('span', { id: 'veloq-pomo-label', text: 'Pomodoro' })
      ])
    ])
  ]);

  /* Hero Center */
  const clockText = el('span', { text: formatClock() });
  const greetingText = el('strong', { text: greeting() });
  const subtitleText = el('span', { text: 'Search the web, open tabs, bookmarks, or type a URL...' });

  const searchInput = el('input', {
    type: 'search',
    placeholder: 'Search with Veloq…',
    autocomplete: 'off'
  });
  const suggestMenu = el('div', { class: 'suggest-menu hidden' });
  const engineBar = el('div', { class: 'engine-bar' });

  function renderEngines() {
    engineBar.replaceChildren(...ENGINES.map(eng => {
      const active = state.engine === eng.id;
      return el('button', {
        class: 'engine-chip' + (active ? ' active' : ''),
        type: 'button',
        text: eng.label,
        style: {
          background: active ? (ENGINE_COLORS[eng.id] || 'var(--accent)') : 'var(--surface)',
          color: active ? '#ffffff' : 'var(--text)',
          border: active ? 'none' : '1px solid var(--border)'
        },
        onClick: () => {
          state.engine = eng.id;
          try { localStorage.setItem('veloq_engine', eng.id); } catch {}
          renderEngines();
          searchInput.focus();
        }
      });
    }));
  }

  async function runSearch(engineOverride) {
    const q = searchInput.value.trim();
    if (!q) return;
    suggestMenu.classList.add('hidden');
    const engine = engineOverride || state.engine;
    if (engine === 'veloq') {
      await B.tabs.open('https://www.google.com/search?q=' + encodeURIComponent(q), false);
      return;
    }
    if (engine === 'aimode') {
      await B.tabs.open('https://www.google.com/search?udm=50&q=' + encodeURIComponent(q), false);
      return;
    }
    const url = toNavUrl(q, engine);
    if (!url) return;
    await B.tabs.open(url, false);
  }

  let suggestTimer = null;
  searchInput.addEventListener('input', () => {
    clearTimeout(suggestTimer);
    const q = searchInput.value.trim();
    if (!q) { suggestMenu.classList.add('hidden'); return; }
    suggestTimer = setTimeout(async () => {
      try {
        const [tabs, bms, hist] = await Promise.all([
          B.tabs.list().catch(() => []),
          B.bookmarks.search(q).catch(() => []),
          B.history.getHistory(q, 'All').catch(() => [])
        ]);
        const ql = q.toLowerCase();
        const items = [];
        for (const t of (tabs || [])) {
          if ((t.title || '').toLowerCase().includes(ql) || (t.url || '').toLowerCase().includes(ql)) {
            items.push({ kind: 'Tab', title: t.title || t.url, sub: t.url, run: () => B.tabs.switchTo(t.tabId ?? t.id) });
          }
          if (items.length >= 3) break;
        }
        for (const bm of (bms || []).slice(0, 3)) {
          items.push({ kind: 'Bookmark', title: bm.title || bm.url, sub: bm.url, run: () => B.tabs.open(bm.url, false) });
        }
        for (const h of (hist || []).slice(0, 3)) {
          items.push({ kind: 'History', title: h.title || h.url, sub: h.url, run: () => B.tabs.open(h.url, false) });
        }
        items.push({ kind: 'AI Mode', title: 'Ask Veloq AI Mode: "' + q + '"', sub: 'Instant AI answer', run: () => runSearch('aimode') });
        suggestMenu.replaceChildren(...items.map(it =>
          el('button', {
            class: 'suggest-item',
            type: 'button',
            onMouseDown: (e) => { e.preventDefault(); it.run(); }
          }, [
            el('span', { class: 'badge', text: it.kind }),
            el('div', { class: 'suggest-meta' }, [
              el('strong', { text: it.title }),
              el('span', { text: it.sub })
            ])
          ])
        ));
        suggestMenu.classList.remove('hidden');
      } catch {
        suggestMenu.classList.add('hidden');
      }
    }, 120);
  });

  searchInput.addEventListener('keydown', (e) => {
    if (e.key === 'Enter') { e.preventDefault(); runSearch(); }
    if (e.key === 'Escape') suggestMenu.classList.add('hidden');
  });
  searchInput.addEventListener('blur', () => setTimeout(() => suggestMenu.classList.add('hidden'), 150));

  const hero = el('section', { class: 'nt-hero' }, [
    el('div', { class: 'nt-clock-row' }, [icon('sparkles'), clockText]),
    el('div', { class: 'nt-greeting' }, [greetingText, subtitleText]),
    el('div', { class: 'search-shell' }, [
      el('div', { class: 'search-box' }, [
        el('span', { class: 'search-icon' }, [icon('search')]),
        searchInput,
        el('button', {
          class: 'ai-mode-pill',
          type: 'button',
          title: 'Search with Veloq AI',
          onClick: () => {
            if (searchInput.value.trim()) runSearch('aimode');
            else B.tabs.open('https://www.google.com/search?udm=50', false);
          }
        }, [icon('sparkles'), el('span', { text: 'AI Mode' })]),
        el('button', { class: 'btn-primary btn-pill', type: 'button', text: 'Search', onClick: () => runSearch() })
      ]),
      suggestMenu
    ]),
    engineBar
  ]);

  /* --- Speed Dial --- */
  const sdRow = el('section', { class: 'sd-row' });

  function renderShortcuts() {
    const tiles = (state.shortcuts || []).map(sc => {
      const tile = el('div', {
        class: 'sd-tile',
        title: sc.url,
        onClick: () => B.tabs.open(sc.url, false)
      }, [
        brandBadge(sc.url, sc.title, 44),
        el('span', { class: 'sd-title', text: sc.title || hostOf(sc.url) }),
        el('button', {
          class: 'sd-del',
          type: 'button',
          title: 'Remove shortcut',
          onClick: async (e) => {
            e.stopPropagation();
            await B.speedDial.removeShortcut(sc.id);
            await loadShortcuts();
            toast('Shortcut removed');
          }
        }, [icon('x')])
      ]);
      return tile;
    });

    tiles.push(el('div', {
      class: 'sd-tile',
      title: 'Add a new shortcut',
      onClick: openAddShortcutModal
    }, [
      el('div', { class: 'sd-add-icon' }, [icon('plus', 'icon icon-lg')]),
      el('span', { class: 'sd-title', text: 'Add site' })
    ]));

    sdRow.replaceChildren(...tiles);
  }

  /* --- Zen / Discover Section --- */
  const discoverSection = el('section', { class: 'discover-section' }, [
    el('div', { class: 'feed-section' }, [
      el('div', { class: 'feed-header' }, [
        el('div', { class: 'feed-tabs' }, [
          el('span', { class: 'badge', style: { padding: '6px 12px', fontSize: '13px' } }, [icon('news'), el('span', { text: 'Veloq Discover' })])
        ]),
        el('div', { style: { display: 'flex', gap: '8px', alignItems: 'center' } }, [
          el('button', { class: 'btn-pill', type: 'button', onClick: () => loadFeed(true) }, [icon('refresh'), el('span', { text: 'Refresh' })])
        ])
      ]),
      el('div', { class: 'feed-grid' })
    ])
  ]);

  function renderCategoryTabs() {} // kept minimal; category chips removed for cleanliness

  function renderFeed() {
    const grid = discoverSection.querySelector('.feed-grid');
    if (!grid) return;
    const articles = state.articles || [];
    if (!articles.length) {
      grid.replaceChildren(el('div', { class: 'empty-state', style: { gridColumn: 'span 12' } }, [
        icon('news', 'icon icon-lg'),
        el('h3', { text: 'Loading live headlines…' }),
        el('p', { text: 'Connect to the internet or click Refresh to load latest stories.' })
      ]));
      return;
    }
    const cards = articles.slice(0, 8).map((art, idx) => {
      const isHero = idx === 0;
      const card = el('article', {
        class: 'news-card' + (isHero ? ' hero-card' : ''),
        onClick: () => art.url && B.tabs.open(art.url, false)
      }, [
        el('div', { class: 'news-art' }, [
          el('div', { class: 'news-art-top' }, [
            el('span', { class: 'news-cat-pill', text: art.category || 'News' }),
            el('span', { class: 'news-source-tag', text: art.source || 'Live Feed' })
          ]),
          el('div', { style: { display: 'flex', justifyContent: 'space-between', alignItems: 'center', opacity: '0.92' } }, [
            el('span', { style: { fontSize: '12px', fontWeight: '600' }, text: art.publishedAt || 'Trending now' }),
            icon('external')
          ])
        ]),
        el('div', { class: 'news-body' }, [
          el('h3', { text: art.title || 'Untitled story' }),
          art.summary ? el('p', { text: art.summary }) : null,
          el('div', { class: 'news-foot' }, [
            el('span', { text: hostOf(art.url) || art.source || 'News' }),
            el('span', { text: 'Read story ·' })
          ])
        ])
      ]);
      if (art.imageUrl) {
        const image = el('img', { class: 'news-photo', alt: '', loading: 'lazy',
          src: '/news-img.png?u=' + encodeURIComponent(art.imageUrl),
          onError: event => event.currentTarget.remove() });
        card.querySelector('.news-art').prepend(image);
      }
      return card;
    });

    const recentList = (state.recent || []).slice(0, 5).map(h =>
      el('button', {
        class: 'recent-item',
        type: 'button',
        onClick: () => B.tabs.open(h.url, false)
      }, [
        brandBadge(h.url, h.title, 30),
        el('div', { class: 'suggest-meta' }, [
          el('strong', { text: h.title || h.domain }),
          el('span', { text: (h.domain || '') + ' · ' + timeAgo(h.timestamp) })
        ])
      ])
    );

    const recentCard = el('aside', { class: 'recent-card' }, [
      el('h3', {}, [
        el('span', { text: 'Jump Back In' }),
        el('button', { class: 'btn-ghost btn-pill', type: 'button', text: 'All', onClick: () => B.command.execute('open_history') })
      ]),
      ...(recentList.length ? recentList : [el('p', { class: 'soft', text: 'Your recently visited sites will appear here automatically.' })])
    ]);

    cards.splice(1, 0, recentCard);
    grid.replaceChildren(...cards);
  }

  /* ---------- Modals ---------- */
  function showModal(title, contentNode) {
    const close = () => backdrop.remove();
    const backdrop = el('div', {
      class: 'modal-backdrop',
      onClick: (e) => { if (e.target === backdrop) close(); }
    }, [
      el('div', { class: 'modal-card' }, [
        el('div', { class: 'modal-head' }, [
          el('h2', { text: title }),
          el('button', { class: 'btn-ghost', type: 'button', onClick: close }, [icon('x')])
        ]),
        contentNode
      ])
    ]);
    document.body.appendChild(backdrop);
    return close;
  }

  function openAddShortcutModal() {
    const titleIn = el('input', { type: 'text', placeholder: 'e.g., GitHub' });
    const urlIn = el('input', { type: 'url', placeholder: 'https://github.com' });
    let close;
    const form = el('form', {
      onSubmit: async (e) => {
        e.preventDefault();
        let u = urlIn.value.trim();
        if (!u) return;
        if (!/^https?:\/\//i.test(u)) u = 'https://' + u;
        const ok = await B.speedDial.addShortcut({ title: titleIn.value.trim() || hostOf(u), url: u });
        if (ok) { await loadShortcuts(); toast('Shortcut added'); closeActiveVeloqModal(); }
      }
    }, [
      el('div', { class: 'field-group' }, [el('label', { text: 'Name' }), titleIn]),
      el('div', { class: 'field-group' }, [el('label', { text: 'Website URL' }), urlIn]),
      el('div', { style: { display: 'flex', justifyContent: 'flex-end', gap: '8px' } }, [
        el('button', { type: 'button', text: 'Cancel', onClick: () => closeActiveVeloqModal() }),
        el('button', { type: 'submit', class: 'btn-primary', text: 'Add Shortcut' })
      ])
    ]);
    close = showModal('Add Speed Dial Shortcut', form);
    titleIn.focus();
  }

  function closeActiveVeloqModal() {
    document.querySelectorAll('.modal-backdrop, .modal-overlay, .veloq-modal-backdrop').forEach(n => n.remove());
  }

  function openWallpaperModal() {
    const listBox = el('div', { style: { display: 'flex', flexDirection: 'column', gap: '10px' } });

    const photoInput = el('input', {
      type: 'file',
      accept: 'image/png,image/jpeg,image/webp,image/bmp',
      style: { display: 'none' }
    });
    const animInput = el('input', {
      type: 'file',
      accept: 'video/mp4,video/webm,image/gif',
      style: { display: 'none' }
    });

    photoInput.addEventListener('change', async () => {
      const file = photoInput.files && photoInput.files[0];
      if (!file) return;
      try {
        await saveWallpaperBlob(file, 'photo');
        state.wallpaper = 'photo';
        try { localStorage.setItem('veloq_wallpaper', 'photo'); } catch {}
        await renderCustomWallpaperFromBlob({ blob: file, mode: 'photo', mime: file.type }, true);
        closeActiveVeloqModal();
        toast('Custom photo applied — colors matched across Veloq');
      } catch {
        toast('Could not apply photo');
      }
    });

    animInput.addEventListener('change', async () => {
      const file = animInput.files && animInput.files[0];
      if (!file) return;
      try {
        await saveWallpaperBlob(file, 'animated');
        state.wallpaper = 'animated';
        try { localStorage.setItem('veloq_wallpaper', 'animated'); } catch {}
        await renderCustomWallpaperFromBlob({ blob: file, mode: 'animated', mime: file.type }, true);
        closeActiveVeloqModal();
        toast('Animated wallpaper live — colors matched across Veloq');
      } catch {
        toast('Could not apply animated wallpaper');
      }
    });

    const cards = [
      {
        id: 'theme',
        title: 'Theme Default',
        sub: 'Pure Frost, Obsidian, Velvet Mist or Crystal Glass',
        action: () => {
          setWallpaper('theme');
          const t = localStorage.getItem('veloq_theme') || 'frost';
          if (t === 'crystal') { syncCrystalDesktopWallpaper(true); } else { B.prefs.set({ theme: t, wallpaper_mode: 'theme', wallpaper_accent: '' }).catch(() => {}); }
          closeActiveVeloqModal();
          toast('Switched to Theme Default');
        }
      },
      {
        id: 'photo',
        title: 'Upload Custom Photo',
        sub: 'JPG, PNG, WebP · Syncs across New Tab, Settings, Search & AI',
        action: () => photoInput.click()
      },
      {
        id: 'animated',
        title: 'Upload Animated Wallpaper',
        sub: 'MP4, WebM or GIF · Live motion + auto browser color matching',
        action: () => animInput.click()
      }
    ];

    cards.forEach((item) => {
      const active = state.wallpaper === item.id;
      const row = el('button', {
        type: 'button',
        class: 'card',
        style: {
          padding: '13px 16px',
          display: 'flex',
          alignItems: 'center',
          justifyContent: 'space-between',
          gap: '12px',
          cursor: 'pointer',
          textAlign: 'left',
          width: '100%',
          border: active ? '1.5px solid var(--accent)' : '1px solid var(--border)'
        },
        onClick: item.action
      }, [
        el('div', {}, [
          el('div', { text: item.title, style: { fontWeight: '700', fontSize: '14px', color: 'var(--text)' } }),
          el('div', { text: item.sub, style: { fontSize: '12px', color: 'var(--text-muted)', marginTop: '3px' } })
        ]),
        el('span', {
          text: active ? 'Active' : 'Select',
          style: {
            fontSize: '12px',
            fontWeight: '700',
            padding: '5px 11px',
            borderRadius: '999px',
            background: active ? 'var(--accent)' : 'var(--accent-soft)',
            color: active ? '#fff' : 'var(--accent)',
            flexShrink: '0'
          }
        })
      ]);
      listBox.appendChild(row);
    });

    listBox.append(photoInput, animInput);
    showModal('Wallpaper & Live Motion', listBox);
  }

  function toggleMode() {
    state.mode = state.mode === 'zen' ? 'discover' : 'zen';
    try { localStorage.setItem('veloq_mode', state.mode); } catch {}
    document.documentElement.classList.toggle('zen-mode', state.mode === 'zen');
    const btn = document.getElementById('veloq-mode-btn');
    const lbl = document.getElementById('veloq-mode-label');
    const modeText = state.mode.charAt(0).toUpperCase() + state.mode.slice(1);
    if (lbl) lbl.textContent = modeText;
    if (btn) btn.classList.toggle('pill-active', state.mode === 'zen');
    toast(modeText + ' Mode');
  }

  function openVeloqQuickModal(titleText, contentNode) {
    const existing = document.getElementById('veloq-quick-modal-backdrop');
    if (existing) existing.remove();
    const isDark = document.documentElement.getAttribute('data-theme') !== 'frost';
    const backdrop = el('div', {
      id: 'veloq-quick-modal-backdrop',
      style: {
        position: 'fixed', inset: '0', zIndex: '9999',
        background: 'rgba(0,0,0,0.45)', backdropFilter: 'blur(8px)',
        display: 'flex', alignItems: 'center', justifyContent: 'center', padding: '16px'
      },
      onClick: (e) => { if (e.target === backdrop) backdrop.remove(); }
    });
    const card = el('div', {
      style: {
        width: '100%', maxWidth: '440px', borderRadius: '18px', padding: '20px',
        background: isDark ? 'rgba(22, 24, 34, 0.92)' : 'rgba(255, 255, 255, 0.94)',
        color: isDark ? '#f5f7ff' : '#111827',
        border: isDark ? '1px solid rgba(255,255,255,0.14)' : '1px solid rgba(0,0,0,0.1)',
        boxShadow: '0 24px 60px rgba(0,0,0,0.35)', backdropFilter: 'blur(24px)'
      }
    }, [
      el('div', { style: { display: 'flex', justifyContent: 'space-between', alignItems: 'center', marginBottom: '14px' } }, [
        el('strong', { text: titleText, style: { fontSize: '16px' } }),
        el('button', {
          type: 'button',
          class: 'btn-pill',
          text: 'Close',
          onClick: () => backdrop.remove()
        })
      ]),
      contentNode
    ]);
    backdrop.appendChild(card);
    document.body.appendChild(backdrop);
    return () => backdrop.remove();
  }

  /* --- Ambient Focus Sound Engine (Offline Web Audio API) --- */
  const ambientAudio = { ctx: null, src: null, gain: null, mode: 'off', volume: 0.35 };
  function stopAmbientSound() {
    try { if (ambientAudio.src) ambientAudio.src.stop(); } catch {}
    ambientAudio.src = null;
    ambientAudio.mode = 'off';
    const audioBtn = document.getElementById('veloq-audio-btn');
    if (audioBtn) audioBtn.classList.remove('pill-active');
  }
  function isNewTabAudioEntry(a) {
    const title = String((a && a.title) || '').toLowerCase();
    const domain = String((a && a.domain) || '').toLowerCase();
    return domain === 'newtab' || title.includes('new tab - veloq') || title === 'new tab';
  }

  async function unmuteCurrentNewTab() {
    try {
      if (!B || !B.audio || !B.audio.getTabAudioList) return;
      const audios = await B.audio.getTabAudioList().catch(() => []);
      for (const a of (audios || [])) {
        if (a.muted && isNewTabAudioEntry(a)) {
          const aid = a.tabId !== undefined ? a.tabId : a.tab_id;
          await B.audio.setMute(aid, false).catch(() => {});
        }
      }
    } catch {}
  }

  function startAmbientSound(mode) {
    stopAmbientSound();
    if (mode === 'off') return;
    unmuteCurrentNewTab();
    const AudioCtx = window.AudioContext || window.webkitAudioContext;
    if (!AudioCtx) return;
    if (!ambientAudio.ctx) ambientAudio.ctx = new AudioCtx();
    const ctx = ambientAudio.ctx;
    if (ctx.state === 'suspended') ctx.resume();
    const bufferSize = ctx.sampleRate * 3;
    const buffer = ctx.createBuffer(1, bufferSize, ctx.sampleRate);
    const data = buffer.getChannelData(0);
    let lastOut = 0.0;
    for (let i = 0; i < bufferSize; i++) {
      const white = Math.random() * 2 - 1;
      if (mode === 'brown') {
        data[i] = (lastOut + (0.02 * white)) / 1.02;
        lastOut = data[i];
        data[i] *= 3.2;
      } else {
        // Soft Rain (pink-like filtered noise)
        data[i] = (lastOut * 0.86) + (white * 0.14);
        lastOut = data[i];
        data[i] *= 1.8;
      }
    }
    const src = ctx.createBufferSource();
    src.buffer = buffer;
    src.loop = true;
    const filter = ctx.createBiquadFilter();
    filter.type = 'lowpass';
    filter.frequency.value = mode === 'brown' ? 420 : 1400;
    const gain = ctx.createGain();
    gain.gain.value = ambientAudio.volume;
    src.connect(filter);
    filter.connect(gain);
    gain.connect(ctx.destination);
    src.start();
    ambientAudio.src = src;
    ambientAudio.gain = gain;
    ambientAudio.mode = mode;
    const audioBtn = document.getElementById('veloq-audio-btn');
    if (audioBtn) audioBtn.classList.add('pill-active');
  }

  async function openAudioModal() {
    const listWrap = el('div', { style: { display: 'flex', flexDirection: 'column', gap: '10px', marginBottom: '16px' } });
    const muteAllBtn = el('button', { type: 'button', class: 'btn-pill', text: 'Mute All' });

    async function renderTabs() {
      const audios = (B && B.audio && B.audio.getTabAudioList)
        ? await B.audio.getTabAudioList().catch(() => [])
        : [];
      const mediaTabs = (audios || []).filter((a) => !isNewTabAudioEntry(a));
      const checkList = mediaTabs.length ? mediaTabs : (audios || []);
      const anyUnmuted = checkList.some((a) => !a.muted);
      muteAllBtn.textContent = (checkList.length && !anyUnmuted) ? 'Unmute All' : 'Mute All';

      if (!audios || !audios.length) {
        listWrap.replaceChildren(
          el('div', {
            text: 'No browser tabs are playing audio right now. Open YouTube or music in a tab to boost or mute it here.',
            style: { fontSize: '13px', opacity: '0.78', lineHeight: '1.5' }
          })
        );
        return 0;
      }
      listWrap.replaceChildren(...audios.map((t) => {
        const tid = t.tabId !== undefined ? t.tabId : t.tab_id;
        const pct = Math.round(
          t.gainPercent !== undefined ? t.gainPercent :
          (t.gain_percent !== undefined ? t.gain_percent :
          (t.gain !== undefined ? t.gain * 100 : 100))
        );
        const pctLabel = el('span', { text: pct + '%', style: { fontSize: '12px', minWidth: '38px', textAlign: 'right' } });
        const slider = el('input', {
          type: 'range', min: '0', max: '300', value: String(pct),
          style: { flex: '1', accentColor: '#6366f1' },
          onInput: async (e) => {
            const v = Math.round(Number(e.target.value));
            pctLabel.textContent = v + '%';
            await B.audio.setGain(tid, v).catch(() => {});
          }
        });
        const muteBtn = el('button', {
          type: 'button',
          class: 'btn-pill',
          text: t.muted ? 'Unmute' : 'Mute',
          onClick: async () => {
            await B.audio.setMute(tid, !t.muted).catch(() => {});
            await renderTabs();
          }
        });
        return el('div', {
          style: {
            padding: '10px 12px', borderRadius: '12px',
            background: 'rgba(128,128,160,0.12)', display: 'flex', flexDirection: 'column', gap: '8px'
          }
        }, [
          el('div', { style: { display: 'flex', justifyContent: 'space-between', alignItems: 'center', gap: '8px' } }, [
            el('span', { text: t.title || 'Audio Tab', style: { fontSize: '13px', fontWeight: '600', overflow: 'hidden', textOverflow: 'ellipsis', whiteSpace: 'nowrap' } }),
            muteBtn
          ]),
          el('div', { style: { display: 'flex', alignItems: 'center', gap: '10px' } }, [slider, pctLabel])
        ]);
      }));
      return audios.length;
    }

    muteAllBtn.addEventListener('click', async () => {
      const audios = await B.audio.getTabAudioList().catch(() => []);
      const mediaTabs = (audios || []).filter((a) => !isNewTabAudioEntry(a));
      const targets = mediaTabs.length ? mediaTabs : (audios || []);
      const nextMute = targets.some((a) => !a.muted);
      for (const a of (nextMute ? targets : (audios || []))) {
        const aid = a.tabId !== undefined ? a.tabId : a.tab_id;
        if (a.muted !== nextMute) await B.audio.setMute(aid, nextMute).catch(() => {});
      }
      await renderTabs();
      toast(nextMute ? 'All media tabs muted' : 'All tabs unmuted');
    });

    const refreshBtn = el('button', {
      type: 'button',
      class: 'btn-pill',
      text: 'Refresh',
      onClick: async () => {
        refreshBtn.textContent = 'Refreshing...';
        refreshBtn.disabled = true;
        const count = await renderTabs();
        setTimeout(() => {
          refreshBtn.textContent = 'Refresh';
          refreshBtn.disabled = false;
        }, 220);
        toast('Audio list refreshed (' + count + ' tab' + (count === 1 ? '' : 's') + ')');
      }
    });

    const resetBtn = el('button', {
      type: 'button',
      class: 'btn-pill',
      text: 'Reset',
      title: 'Reset all tabs to 100% and unmute',
      onClick: async () => {
        const audios = await B.audio.getTabAudioList().catch(() => []);
        for (const a of (audios || [])) {
          const aid = a.tabId !== undefined ? a.tabId : a.tab_id;
          await B.audio.setGain(aid, 100).catch(() => {});
          if (a.muted) await B.audio.setMute(aid, false).catch(() => {});
        }
        await renderTabs();
        toast('All tabs reset to 100%');
      }
    });

    await renderTabs();

    const ambStatus = el('span', { text: 'Active: ' + ambientAudio.mode.toUpperCase(), style: { fontSize: '12px', opacity: '0.75' } });
    const ambVol = el('input', {
      type: 'range', min: '5', max: '100', value: String(Math.round(ambientAudio.volume * 100)),
      style: { width: '100%', accentColor: '#6366f1', marginTop: '8px' },
      onInput: (e) => {
        ambientAudio.volume = Number(e.target.value) / 100;
        if (ambientAudio.gain) ambientAudio.gain.gain.value = ambientAudio.volume;
      }
    });

    const body = el('div', {}, [
      el('div', { style: { display: 'flex', justifyContent: 'space-between', alignItems: 'center', marginBottom: '8px', gap: '6px' } }, [
        el('span', { text: 'Active Tabs', style: { fontSize: '12px', fontWeight: '600', opacity: '0.8' } }),
        el('div', { style: { display: 'flex', gap: '6px', flexWrap: 'wrap' } }, [
          refreshBtn,
          resetBtn,
          muteAllBtn
        ])
      ]),
      listWrap,
      el('div', { style: { borderTop: '1px solid rgba(128,128,160,0.2)', paddingTop: '12px' } }, [
        el('div', { style: { display: 'flex', justifyContent: 'space-between', alignItems: 'center', marginBottom: '8px' } }, [
          el('span', { text: 'Focus Ambient Sound', style: { fontSize: '13px', fontWeight: '600' } }),
          ambStatus
        ]),
        el('div', { style: { display: 'flex', gap: '8px', flexWrap: 'wrap' } }, [
          el('button', { type: 'button', class: 'btn-pill', text: 'Soft Rain', onClick: () => { startAmbientSound('rain'); ambStatus.textContent = 'Active: RAIN'; toast('Soft Rain playing'); } }),
          el('button', { type: 'button', class: 'btn-pill', text: 'Warm Focus', onClick: () => { startAmbientSound('brown'); ambStatus.textContent = 'Active: WARM FOCUS'; toast('Warm Focus sound playing'); } }),
          el('button', { type: 'button', class: 'btn-pill', text: 'Stop Sound', onClick: () => { stopAmbientSound(); ambStatus.textContent = 'Active: OFF'; toast('Ambient sound stopped'); } })
        ]),
        ambVol
      ])
    ]);
    openVeloqQuickModal('Veloq Audio Mixer', body);
  }

  /* --- Live Pomodoro Focus Timer --- */
  const pomoState = {
    totalSec: 25 * 60,
    leftSec: 25 * 60,
    running: false,
    intervalId: null,
    label: 'Focus (25m)',
    onTickUi: null,
    audioCtx: null,
    origTitle: document.title || 'New Tab - Veloq'
  };
  function fmtPomo(sec) {
    const total = Math.max(0, Math.floor(sec));
    const h = Math.floor(total / 3600);
    const m = Math.floor((total % 3600) / 60);
    const s = total % 60;
    if (h > 0) {
      return String(h).padStart(2, '0') + ':' + String(m).padStart(2, '0') + ':' + String(s).padStart(2, '0');
    }
    return String(m).padStart(2, '0') + ':' + String(s).padStart(2, '0');
  }
  function unlockPomoAudio() {
    try {
      const AudioCtx = window.AudioContext || window.webkitAudioContext;
      if (!AudioCtx) return;
      if (!pomoState.audioCtx) pomoState.audioCtx = new AudioCtx();
      if (pomoState.audioCtx.state === 'suspended') {
        pomoState.audioCtx.resume().catch(() => {});
      }
    } catch {}
  }
  function syncPomoPill() {
    const lbl = document.getElementById('veloq-pomo-label');
    const btn = document.getElementById('veloq-pomo-btn');
    if (lbl) lbl.textContent = pomoState.running ? fmtPomo(pomoState.leftSec) : 'Pomodoro';
    if (btn) btn.classList.toggle('pill-active', pomoState.running);
    if (pomoState.onTickUi) pomoState.onTickUi();
  }
  async function playPomoChime() {
    await unmuteCurrentNewTab();
    setTimeout(() => {
      try {
        const AudioCtx = window.AudioContext || window.webkitAudioContext;
        if (!AudioCtx) return;
        if (!pomoState.audioCtx) pomoState.audioCtx = new AudioCtx();
        const ctx = pomoState.audioCtx;
        if (ctx.state === 'suspended') ctx.resume().catch(() => {});
        // Clear, unmistakable double 3-note bell chime
        const notes = [
          { f: 587.33, t: 0.00, d: 0.28 },
          { f: 880.00, t: 0.22, d: 0.32 },
          { f: 1174.66, t: 0.46, d: 0.52 },
          { f: 587.33, t: 1.15, d: 0.28 },
          { f: 880.00, t: 1.37, d: 0.32 },
          { f: 1174.66, t: 1.61, d: 0.65 }
        ];
        const base = ctx.currentTime + 0.02;
        notes.forEach((n) => {
          const osc = ctx.createOscillator();
          const gain = ctx.createGain();
          osc.type = 'triangle';
          osc.frequency.setValueAtTime(n.f, base + n.t);
          gain.gain.setValueAtTime(0.001, base + n.t);
          gain.gain.linearRampToValueAtTime(0.42, base + n.t + 0.03);
          gain.gain.exponentialRampToValueAtTime(0.001, base + n.t + n.d);
          osc.connect(gain);
          gain.connect(ctx.destination);
          osc.start(base + n.t);
          osc.stop(base + n.t + n.d + 0.02);
        });
      } catch {}
    }, 35);
  }
  function closeActiveQuickModal(innerEl) {
    try {
      let cur = innerEl;
      for (let i = 0; i < 6 && cur; i++, cur = cur.parentElement) {
        const btns = cur.querySelectorAll ? cur.querySelectorAll('button') : [];
        for (const b of btns) {
          if ((b.textContent || '').trim() === 'Close') {
            b.click();
            return;
          }
        }
      }
    } catch {}
  }
  function showPomodoroCompletePopup(completedLabel) {
    document.title = "Time's Up! - Veloq Pomodoro";
    try {
      if ('Notification' in window && Notification.permission === 'granted') {
        new Notification("Veloq Pomodoro — Time's Up!", {
          body: completedLabel + ' is complete. Great job!'
        });
      }
    } catch {}

    const doneBody = el('div', { style: { textAlign: 'center', padding: '8px 4px 4px' } }, [
      el('div', {
        text: "TIME'S UP!",
        style: {
          display: 'inline-block', padding: '4px 12px', borderRadius: '999px',
          background: 'rgba(99,102,241,0.22)', border: '1px solid rgba(129,140,248,0.45)',
          fontSize: '11px', fontWeight: '700', letterSpacing: '1px', marginBottom: '10px'
        }
      }),
      el('div', {
        text: '00:00',
        style: { fontSize: '48px', fontWeight: '800', letterSpacing: '2px', margin: '4px 0 6px' }
      }),
      el('div', {
        text: completedLabel + ' complete!',
        style: { fontSize: '15px', fontWeight: '600', marginBottom: '6px' }
      }),
      el('div', {
        text: 'Your focus session has ended. Take a quick break or start the next round.',
        style: { fontSize: '13px', opacity: '0.78', marginBottom: '18px', lineHeight: '1.5' }
      }),
      el('div', { style: { display: 'flex', justifyContent: 'center', gap: '8px', flexWrap: 'wrap' } }, [
        el('button', {
          type: 'button', class: 'btn-primary btn-pill', text: 'Restart Timer',
          onClick: () => {
            document.title = pomoState.origTitle;
            pomoState.leftSec = pomoState.totalSec;
            openPomodoroModal();
            togglePomoRun();
          }
        }),
        el('button', {
          type: 'button', class: 'btn-pill', text: 'Short Break (5m)',
          onClick: () => {
            document.title = pomoState.origTitle;
            setPomoPreset(5, 'Short Break (5m)');
            openPomodoroModal();
            togglePomoRun();
          }
        }),
        el('button', {
          type: 'button', class: 'btn-pill', text: 'Done',
          onClick: () => {
            document.title = pomoState.origTitle;
            closeActiveQuickModal(doneBody);
          }
        })
      ])
    ]);
    openVeloqQuickModal("Time's Up! — Veloq Pomodoro", doneBody);
  }
  function stopPomoInterval() {
    if (pomoState.intervalId) { clearInterval(pomoState.intervalId); pomoState.intervalId = null; }
    pomoState.running = false;
    syncPomoPill();
  }
  function togglePomoRun() {
    if (pomoState.running) {
      stopPomoInterval();
      return;
    }
    unlockPomoAudio();
    unmuteCurrentNewTab();
    document.title = pomoState.origTitle;
    try {
      if ('Notification' in window && Notification.permission === 'default') {
        Notification.requestPermission().catch(() => {});
      }
    } catch {}
    if (pomoState.leftSec <= 0) pomoState.leftSec = pomoState.totalSec;
    pomoState.running = true;
    pomoState.intervalId = setInterval(() => {
      pomoState.leftSec = Math.max(0, pomoState.leftSec - 1);
      if (pomoState.leftSec === 0) {
        const doneLabel = pomoState.label;
        stopPomoInterval();
        playPomoChime();
        toast(doneLabel + ' complete!');
        showPomodoroCompletePopup(doneLabel);
      } else {
        syncPomoPill();
      }
    }, 1000);
    syncPomoPill();
  }
  function setPomoPreset(mins, label) {
    stopPomoInterval();
    document.title = pomoState.origTitle;
    pomoState.totalSec = mins * 60;
    pomoState.leftSec = mins * 60;
    pomoState.label = label;
    syncPomoPill();
  }

  function openPomodoroModal() {
    document.title = pomoState.origTitle;
    const timeDisplay = el('div', {
      text: fmtPomo(pomoState.leftSec),
      style: { fontSize: '46px', fontWeight: '700', textAlign: 'center', letterSpacing: '2px', margin: '10px 0 4px' }
    });
    const modeDisplay = el('div', {
      text: pomoState.label,
      style: { fontSize: '13px', opacity: '0.78', textAlign: 'center', marginBottom: '16px' }
    });
    const startBtn = el('button', {
      type: 'button',
      class: 'btn-primary btn-pill',
      text: pomoState.running ? 'Pause' : 'Start Focus',
      onClick: () => togglePomoRun()
    });
    pomoState.onTickUi = () => {
      timeDisplay.textContent = fmtPomo(pomoState.leftSec);
      modeDisplay.textContent = pomoState.label;
      startBtn.textContent = pomoState.running ? 'Pause' : 'Start Focus';
    };

    let savedMin = '25';
    try {
      const mVal = localStorage.getItem('veloq_pomo_custom_min');
      if (mVal && Number(mVal) >= 0) savedMin = mVal;
    } catch {}

    const customMinInput = el('input', {
      type: 'number', min: '0', max: '999', value: savedMin, placeholder: 'Min',
      style: {
        width: '68px', padding: '6px 8px', borderRadius: '10px', textAlign: 'center',
        border: '1px solid rgba(128,128,160,0.35)', background: 'rgba(128,128,160,0.12)',
        color: 'inherit', fontSize: '13px', fontWeight: '600'
      }
    });
    const customSecInput = el('input', {
      type: 'number', min: '0', max: '59', value: '0', placeholder: 'Sec',
      style: {
        width: '64px', padding: '6px 8px', borderRadius: '10px', textAlign: 'center',
        border: '1px solid rgba(128,128,160,0.35)', background: 'rgba(128,128,160,0.12)',
        color: 'inherit', fontSize: '13px', fontWeight: '600'
      }
    });
    const applyCustomTime = () => {
      unlockPomoAudio();
      const mins = Math.max(0, Math.min(999, Math.floor(Number(customMinInput.value) || 0)));
      const secs = Math.max(0, Math.min(59, Math.floor(Number(customSecInput.value) || 0)));
      const total = mins * 60 + secs;
      if (total <= 0) {
        toast('Enter a valid time (at least 1 second)');
        return;
      }
      customMinInput.value = String(mins);
      customSecInput.value = String(secs);
      try { localStorage.setItem('veloq_pomo_custom_min', String(mins)); } catch {}
      stopPomoInterval();
      pomoState.totalSec = total;
      pomoState.leftSec = total;
      const lblParts = [];
      if (mins > 0) lblParts.push(mins + 'm');
      if (secs > 0) lblParts.push(secs + 's');
      pomoState.label = 'Custom Focus (' + lblParts.join(' ') + ')';
      syncPomoPill();
      toast('Timer set to ' + fmtPomo(total));
    };
    const onCustomKey = (e) => { if (e.key === 'Enter') { e.preventDefault(); applyCustomTime(); } };
    customMinInput.addEventListener('keydown', onCustomKey);
    customSecInput.addEventListener('keydown', onCustomKey);

    const body = el('div', {}, [
      el('div', { style: { display: 'flex', justifyContent: 'center', gap: '8px', flexWrap: 'wrap' } }, [
        el('button', { type: 'button', class: 'btn-pill', text: 'Focus 25m', onClick: () => setPomoPreset(25, 'Focus (25m)') }),
        el('button', { type: 'button', class: 'btn-pill', text: 'Short 5m', onClick: () => setPomoPreset(5, 'Short Break (5m)') }),
        el('button', { type: 'button', class: 'btn-pill', text: 'Long 15m', onClick: () => setPomoPreset(15, 'Long Break (15m)') })
      ]),
      el('div', {
        style: {
          display: 'flex', justifyContent: 'center', alignItems: 'center', gap: '6px',
          marginTop: '12px', flexWrap: 'wrap'
        }
      }, [
        el('span', { text: 'Custom:', style: { fontSize: '12px', opacity: '0.8', fontWeight: '600' } }),
        customMinInput,
        el('span', { text: 'm', style: { fontSize: '12px', opacity: '0.75' } }),
        customSecInput,
        el('span', { text: 's', style: { fontSize: '12px', opacity: '0.75' } }),
        el('button', { type: 'button', class: 'btn-pill', text: 'Set Time', onClick: applyCustomTime })
      ]),
      timeDisplay,
      modeDisplay,
      el('div', { style: { display: 'flex', justifyContent: 'center', gap: '10px' } }, [
        startBtn,
        el('button', {
          type: 'button', class: 'btn-pill', text: 'Reset',
          onClick: () => { stopPomoInterval(); pomoState.leftSec = pomoState.totalSec; syncPomoPill(); }
        })
      ])
    ]);
    openVeloqQuickModal('Veloq Pomodoro Timer', body);
  }
  async function openShieldModal() {
    const wl = await B.shield.getWhitelist().catch(() => []);
    const s = state.shield;
    const domainIn = el('input', { type: 'text', placeholder: 'example.com' });
    const wlBox = el('div', { style: { display: 'flex', flexWrap: 'wrap', gap: '6px', marginTop: '10px' } });

    function drawWl(list) {
      wlBox.replaceChildren(...(list.length ? list.map(d =>
        el('button', {
          class: 'btn-pill',
          type: 'button',
          onClick: async () => {
            await B.shield.removeWhitelist(d);
            drawWl(await B.shield.getWhitelist().catch(() => []));
            toast('Removed ' + d);
          }
        }, [el('span', { text: d }), icon('x')])
      ) : [el('span', { class: 'muted', text: 'No whitelisted domains.' })]));
    }
    drawWl(wl || []);

    const body = el('div', {}, [
      el('div', { class: 'stat-grid-3' }, [
        el('div', { class: 'stat-mini' }, [el('strong', { text: String(s.adsBlocked) }), el('span', { text: 'Ads Blocked' })]),
        el('div', { class: 'stat-mini' }, [el('strong', { text: String(s.trackersBlocked) }), el('span', { text: 'Trackers Blocked' })]),
        el('div', { class: 'stat-mini' }, [el('strong', { text: formatBytes(s.bytesSaved) }), el('span', { text: 'Data Saved' })])
      ]),
      el('div', { class: 'field-group' }, [
        el('label', { text: 'Whitelist a Domain' }),
        el('div', { style: { display: 'flex', gap: '8px' } }, [
          domainIn,
          el('button', {
            class: 'btn-primary',
            type: 'button',
            text: 'Add',
            onClick: async () => {
              const d = domainIn.value.trim();
              if (!d) return;
              await B.shield.whitelist(d);
              domainIn.value = '';
              drawWl(await B.shield.getWhitelist().catch(() => []));
              toast('Whitelisted ' + d);
            }
          })
        ]),
        wlBox
      ])
    ]);
    showModal('Veloq Shield (Rust Engine)', body);
  }

  /* ---------- Data loaders ---------- */
  async function loadShortcuts() {
    state.shortcuts = await B.speedDial.getShortcuts().catch(() => []); try { localStorage.setItem('veloq_shortcuts_cache', JSON.stringify(state.shortcuts)); } catch {}
    renderShortcuts();
  }

  async function loadStats() {
    try {
      const [s, p] = await Promise.all([
        B.shield.getStats().catch(() => state.shield),
        B.system.performance().catch(() => state.perf)
      ]);
      state.shield = s;
      state.perf = p;
      const total = Number(s.adsBlocked || 0) + Number(s.trackersBlocked || 0);
      shieldLabel.textContent = `Shield: ${total} blocked`;
      const mb = p.workingSetMb ?? p.working_set_mb ?? 0;
      const tabs = p.openTabs ?? p.open_tabs ?? 1;
      perfLabel.textContent = `${mb} MB · ${tabs} tab${tabs === 1 ? '' : 's'}`;
    } catch {}
  }

  async function loadWeather(notify) {
    try {
      const w = await B.news.weather();
      if (w) {
        state.weather = w;
        const temp = w.tempC ?? w.temp_c ?? '--';
        weatherLabel.textContent = `${temp} · ${w.location || 'Local'}`;
        if (notify) toast(`${w.location || 'Weather'}: ${temp} (${w.condition || ''})`);
      }
    } catch { weatherLabel.textContent = 'Weather'; }
  }

  async function loadWorkspaces() {
    state.workspaces = await B.workspaces.list().catch(() => []);
    wsLabel.textContent = `Workspaces (${state.workspaces.length})`;
  }

  async function loadFeed(notify) {
    try {
      state.articles = await B.news.feed(state.category).catch(() => []);
      renderFeed();
      if (notify) toast('Discover feed refreshed');
    } catch {}
  }

  async function loadRecent() {
    state.recent = await B.history.getHistory('', 'All').catch(() => []);
    renderFeed();
  }

  B.on('veloq_shield_updated', (s) => {
    state.shield = s;
    shieldLabel.textContent = `Shield: ${Number(s.adsBlocked || 0) + Number(s.trackersBlocked || 0)} blocked`;
  });
  B.on('veloq_speeddial_updated', (list) => { state.shortcuts = list || []; renderShortcuts(); });

  /* ---------- Assemble ---------- */
  root.append(topbar, hero, sdRow, discoverSection);
  document.documentElement.classList.toggle('zen-mode', state.mode === 'zen');

  setWallpaper(state.wallpaper);
  renderEngines();
  renderShortcuts();
  renderFeed();

  await Promise.all([loadShortcuts(), loadStats(), loadWeather(false), loadWorkspaces(), loadRecent(), loadFeed(false)]);

  setInterval(() => {
    clockText.textContent = formatClock();
    if (!document.hidden) loadStats();
  }, 15000);
})();

/* CSS variable read helper for modal rows (keeps CSP-safe inline style usage) */
function var_css(name) {
  return getComputedStyle(document.documentElement).getPropertyValue(name).trim();
}
