(async function() {
  'use strict';
  const { el, hostOf, toast, initTheme, saveTheme } = window.VeloqUI;
  const B = window.VeloqBridge;
  initTheme();

  const params = new URLSearchParams(window.location.search);
  const initialQ = params.get('q') || '';
  const initialMode = params.get('mode') === 'ai' ? 'ai' : 'all';

  const TABS = [
    { id: 'ai', label: 'AI Mode', ai: true },
    { id: 'all', label: 'All' },
    { id: 'news', label: 'News' },
    { id: 'images', label: 'Images' },
    { id: 'videos', label: 'Videos' },
    { id: 'google', label: 'Google' }
  ];

  const state = {
    mode: initialMode,
    query: initialQ,
    results: [],
    instantTitle: '',
    instantSummary: '',
    instantUrl: '',
    aiDeepText: '',
    aiDeepLoading: false,
    loading: false,
    elapsedMs: 0
  };

  const preconnected = new Set();
  function preconnectUrl(rawUrl) {
    try {
      const origin = new URL(rawUrl).origin;
      if (preconnected.has(origin)) return;
      preconnected.add(origin);
      const l = document.createElement('link');
      l.rel = 'preconnect';
      l.href = origin;
      document.head.appendChild(l);
    } catch {}
  }

  const app = document.getElementById('app');
  const shell = el('div', { class: 'vs-shell' });

  const searchInput = el('input', {
    type: 'search',
    value: initialQ,
    placeholder: 'Search with Veloq or ask AI Mode...',
    autocomplete: 'off'
  });

  const clearBtn = el('button', {
    class: 'vs-clear-btn',
    type: 'button',
    text: '×',
    title: 'Clear',
    onClick: () => { searchInput.value = ''; searchInput.focus(); }
  });

  const themeBtn = el('button', {
    class: 'vs-icon-pill',
    type: 'button',
    text: 'Glass Theme',
    onClick: () => {
      const cur = document.documentElement.getAttribute('data-theme');
      saveTheme(cur === 'frost' ? 'ocean' : 'frost');
    }
  });

  const tabsRow = el('div', { class: 'vs-tabs' });

  const header = el('header', { class: 'vs-header' }, [
    el('div', { class: 'vs-header-inner' }, [
      el('div', { class: 'vs-top-row' }, [
        el('div', {
          class: 'vs-logo',
          onClick: () => B.tabs.open('chrome://veloq-newtab/', false)
        }, [
          el('div', { class: 'vs-logo-mark', text: 'V' }),
          el('span', { class: 'vs-logo-text', text: 'Veloq' })
        ]),
        el('div', { class: 'vs-searchbar' }, [
          searchInput,
          clearBtn,
          el('button', {
            class: 'vs-go-btn',
            type: 'button',
            text: 'Search',
            onClick: () => doSearch()
          })
        ]),
        el('div', { class: 'vs-right-actions' }, [
          themeBtn,
          el('button', {
            class: 'vs-icon-pill',
            type: 'button',
            text: 'New Tab',
            onClick: () => B.tabs.open('chrome://veloq-newtab/', false)
          })
        ])
      ]),
      tabsRow
    ])
  ]);

  const mainEl = el('main', { class: 'vs-main' });
  const leftCol = el('div', {});
  const rightCol = el('aside', {});
  mainEl.append(leftCol, rightCol);

  shell.append(header, mainEl);
  app.replaceChildren(shell);

  function renderTabs() {
    tabsRow.replaceChildren(...TABS.map(t => {
      const cls = 'vs-tab' + (t.ai ? ' ai-tab' : '') + (state.mode === t.id ? ' active' : '');
      return el('button', {
        class: cls,
        type: 'button',
        text: (t.ai ? '✦ ' : '') + t.label,
        onClick: () => {
          const q = searchInput.value.trim() || state.query;
          if (t.id === 'images') {
            B.tabs.open('https://www.bing.com/images/search?q=' + encodeURIComponent(q), false);
            return;
          }
          if (t.id === 'videos') {
            B.tabs.open('https://www.youtube.com/results?search_query=' + encodeURIComponent(q), false);
            return;
          }
          if (t.id === 'google') {
            B.tabs.open('https://www.google.com/search?q=' + encodeURIComponent(q), false);
            return;
          }
          state.mode = t.id;
          renderTabs();
          if (t.id === 'news' && q) {
            doSearch(q + ' latest news', false);
            return;
          }
          renderAll();
        }
      });
    }));
  }

  function buildAiOverviewCard(isFullAi) {
    const topResults = state.results.slice(0, isFullAi ? 6 : 4);
    const hasData = state.instantSummary || topResults.length > 0 || state.aiDeepText;
    if (!hasData && !state.loading) return null;

    const card = el('section', { class: 'vs-ai-card' });

    const head = el('div', { class: 'vs-ai-head' }, [
      el('span', { class: 'vs-ai-badge', text: isFullAi ? '✦ Veloq AI Mode' : '✦ Veloq AI Overview' }),
      el('div', { style: { display: 'flex', gap: '8px' } }, [
        !isFullAi ? el('button', {
          class: 'vs-chip-btn',
          type: 'button',
          text: 'Open AI Mode →',
          onClick: () => { state.mode = 'ai'; renderTabs(); renderAll(); }
        }) : el('button', {
          class: 'vs-chip-btn',
          type: 'button',
          text: state.aiDeepLoading ? 'Generating...' : 'Deep AI Answer',
          onClick: () => runDeepAi()
        }),
        el('button', {
          class: 'vs-chip-btn',
          type: 'button',
          text: 'Google AI Mode ↗',
          onClick: () => B.tabs.open('https://www.google.com/search?udm=50&q=' + encodeURIComponent(state.query), false)
        })
      ])
    ]);
    card.appendChild(head);

    if (state.loading) {
      card.appendChild(el('div', { class: 'vs-ai-body', text: 'Analyzing live web sources for "' + state.query + '"...' }));
      return card;
    }

    const leadText = state.aiDeepText || state.instantSummary ||
      (topResults[0] ? (topResults[0].snippet || topResults[0].title) : '');
    if (leadText) {
      card.appendChild(el('div', { class: 'vs-ai-body', text: leadText }));
    }

    if (topResults.length > 0) {
      const ul = el('ul', { class: 'vs-ai-points' });
      topResults.slice(0, isFullAi ? 5 : 3).forEach((r, idx) => {
        if (!r.snippet) return;
        const li = el('li', {}, [
          el('strong', { text: (r.title || hostOf(r.url)) + ': ' }),
          el('span', { text: r.snippet }),
          el('a', {
            class: 'vs-cite',
            text: String(idx + 1),
            onClick: (e) => { e.preventDefault(); B.tabs.open(r.url, false); }
          })
        ]);
        ul.appendChild(li);
      });
      if (ul.children.length > 0) card.appendChild(ul);

      if (isFullAi) {
        const strip = el('div', { class: 'vs-sources-strip' }, topResults.map((r, i) =>
          el('div', {
            class: 'vs-source-chip',
            onMouseEnter: () => preconnectUrl(r.url),
            onClick: () => B.tabs.open(r.url, false)
          }, [
            el('div', { class: 'vs-source-chip-title', text: '[' + (i + 1) + '] ' + (r.title || r.url) }),
            el('div', { class: 'vs-source-chip-host', text: hostOf(r.url) })
          ])
        ));
        card.appendChild(strip);
      }
    }

    const followUps = [
      state.query + ' explained simply',
      state.query + ' latest updates 2026',
      state.query + ' pros and cons',
      'best alternatives to ' + state.query
    ];
    card.appendChild(el('div', { class: 'vs-followups' }, followUps.map(fq =>
      el('button', {
        class: 'vs-chip-btn',
        type: 'button',
        text: '↳ ' + fq,
        onClick: () => { searchInput.value = fq; doSearch(fq, true); }
      })
    )));

    return card;
  }

  async function runDeepAi() {
    if (state.aiDeepLoading || !state.query) return;
    state.aiDeepLoading = true;
    renderAll();
    try {
      const context = state.results.slice(0, 4).map((r, i) =>
        '[' + (i + 1) + '] ' + r.title + ': ' + r.snippet
      ).join('\n');
      const prompt = 'Answer concisely and clearly for query: "' + state.query + '".\nWeb context:\n' + context;
      const res = await B.call('queryAi', '', prompt);
      const reply = res && (res.reply || res.text || res.response || res.answer);
      if (reply && !/configure|api key|error/i.test(reply)) {
        state.aiDeepText = reply;
      } else {
        toast('Tip: Local Ollama or API key not set — showing live web AI synthesis');
      }
    } catch {
      toast('Showing live web AI synthesis');
    }
    state.aiDeepLoading = false;
    renderAll();
  }

  function renderAll() {
    const isAi = state.mode === 'ai';
    mainEl.className = 'vs-main' + (isAi ? ' ai-full' : '');
    leftCol.replaceChildren();
    rightCol.replaceChildren();

    const aiCard = buildAiOverviewCard(isAi);
    if (aiCard) leftCol.appendChild(aiCard);

    if (state.loading) {
      const sk = el('div', { class: 'vs-results' }, [
        el('div', { class: 'vs-skeleton' }),
        el('div', { class: 'vs-skeleton' }),
        el('div', { class: 'vs-skeleton' })
      ]);
      leftCol.appendChild(sk);
      return;
    }

    if (!isAi) {
      leftCol.appendChild(el('div', { class: 'vs-meta-bar' }, [
        el('span', { text: state.results.length + ' results for "' + state.query + '"' }),
        el('span', { text: state.elapsedMs ? (state.elapsedMs + ' ms · Veloq Turbo') : '' })
      ]));
    }

    if (state.results.length === 0 && state.query) {
      leftCol.appendChild(el('div', { class: 'vs-result' }, [
        el('h3', { class: 'vs-title', text: 'No direct results found for "' + state.query + '"' }),
        el('p', { class: 'vs-snippet', text: 'Try refining your keywords or open directly in Google.' })
      ]));
    } else {
      const list = el('div', { class: 'vs-results' }, state.results.map(r => {
        const host = hostOf(r.url) || 'web';
        const initial = (host.replace(/^www\./, '')[0] || 'V').toUpperCase();
        const favWrap = el('div', { class: 'vs-favicon' }, [
          el('img', {
            src: 'https://www.google.com/s2/favicons?sz=32&domain=' + encodeURIComponent(host),
            alt: '',
            onError: ev => { ev.currentTarget.replaceWith(document.createTextNode(initial)); }
          })
        ]);
        return el('article', {
          class: 'vs-result',
          onMouseEnter: () => preconnectUrl(r.url),
          onClick: () => B.tabs.open(r.url, false)
        }, [
          el('div', { class: 'vs-result-site' }, [
            favWrap,
            el('span', { class: 'vs-domain', text: host })
          ]),
          el('h3', { class: 'vs-title', text: r.title || r.url }),
          el('p', { class: 'vs-snippet', text: r.snippet || '' })
        ]);
      }));
      leftCol.appendChild(list);
    }

    if (!isAi) {
      const side = el('div', { class: 'vs-side-card' }, [
        el('h3', { text: state.instantTitle || state.query || 'Veloq Search' }),
        el('p', { text: state.instantSummary || 'Private, ad-free search powered by Veloq Turbo with hover-preconnect for instant page loads.' }),
        el('div', { class: 'vs-side-links' }, [
          state.instantUrl ? el('button', {
            class: 'vs-chip-btn',
            type: 'button',
            text: 'Read Full Article ↗',
            onClick: () => B.tabs.open(state.instantUrl, false)
          }) : null,
          el('button', {
            class: 'vs-chip-btn',
            type: 'button',
            text: '✦ Switch to Veloq AI Mode',
            onClick: () => { state.mode = 'ai'; renderTabs(); renderAll(); }
          }),
          el('button', {
            class: 'vs-chip-btn',
            type: 'button',
            text: 'Open in Google ↗',
            onClick: () => B.tabs.open('https://www.google.com/search?q=' + encodeURIComponent(state.query), false)
          })
        ].filter(Boolean))
      ]);
      rightCol.appendChild(side);
    }
  }

  async function doSearch(overrideQuery, updateUrl = true) {
    const q = (overrideQuery != null ? overrideQuery : searchInput.value).trim();
    if (!q) return;
    state.query = q;
    state.loading = true;
    state.aiDeepText = '';
    state.results = [];
    state.instantTitle = '';
    state.instantSummary = '';
    state.instantUrl = '';
    document.title = q + ' - Veloq Search';
    if (updateUrl) {
      try {
        const suffix = state.mode === 'ai' ? '&mode=ai' : '';
        window.history.replaceState(null, '', 'chrome://veloq-search/?q=' + encodeURIComponent(q) + suffix);
      } catch {}
    }
    renderTabs();
    renderAll();

    const t0 = performance.now();
    try {
      const res = await B.call('searchWeb', q);
      state.results = (res && res.results) || [];
      state.instantTitle = (res && res.instantTitle) || '';
      state.instantSummary = (res && res.instantSummary) || '';
      state.instantUrl = (res && res.instantUrl) || '';
      state.elapsedMs = Math.round(performance.now() - t0);
      // Preconnect top 2 results immediately for instant open
      state.results.slice(0, 2).forEach(r => preconnectUrl(r.url));
    } catch {
      state.results = [];
      toast('Search temporarily unavailable — try Google tab');
    }
    state.loading = false;
    renderAll();
  }

  searchInput.addEventListener('keydown', (e) => {
    if (e.key === 'Enter') { e.preventDefault(); doSearch(); }
  });

  renderTabs();
  if (initialQ) {
    doSearch(initialQ, false);
  } else {
    renderAll();
    searchInput.focus();
  }
})();