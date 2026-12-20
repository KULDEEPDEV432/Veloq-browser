(async function() {
  'use strict';
  const { el, icon, brandBadge, timeAgo, toast, initTheme, buildThemeSwitcher } = window.VeloqUI;
  const B = window.VeloqBridge;
  initTheme();

  let filter = 'All';
  let query = '';
  let entries = [];

  const app = document.getElementById('app');
  const shell = el('div', { class: 'page-shell' });
  app.replaceChildren(shell);

  const sub = el('p', { text: 'Your browsing timeline' });
  const searchIn = el('input', { type: 'search', class: 'hist-search', placeholder: 'Search history by title or site...' });
  const filterWrap = el('div', { style: { display: 'flex', gap: '6px' } });
  const listWrap = el('div');

  const header = el('header', { class: 'page-header' }, [
    el('div', { class: 'page-title-wrap' }, [
      el('div', { class: 'brand-mark' }, [icon('history')]),
      el('div', {}, [el('h1', { text: 'History' }), sub])
    ]),
    el('div', { style: { display: 'flex', gap: '8px', alignItems: 'center' } }, [
      buildThemeSwitcher(),
      el('button', {
        class: 'btn-danger btn-pill',
        type: 'button',
        onClick: async () => {
          await B.history.clearAll();
          await load();
          toast('Recent history cleared');
        }
      }, [icon('trash'), el('span', { text: 'Clear Recent' })])
    ])
  ]);

  let timer = null;
  searchIn.addEventListener('input', () => {
    clearTimeout(timer);
    query = searchIn.value.trim();
    timer = setTimeout(load, 160);
  });

  function renderFilters() {
    filterWrap.replaceChildren(...['All', 'Today', 'Yesterday'].map(f =>
      el('button', {
        class: 'btn-pill' + (filter === f ? ' active' : ''),
        type: 'button',
        text: f,
        onClick: () => { filter = f; renderFilters(); load(); }
      })
    ));
  }

  function bucketOf(ts) {
    const d = new Date(ts).toDateString();
    const today = new Date().toDateString();
    const yest = new Date(Date.now() - 86400000).toDateString();
    if (d === today) return 'Today';
    if (d === yest) return 'Yesterday';
    return 'Earlier';
  }

  function render() {
    sub.textContent = `${entries.length} site(s) found`;
    if (!entries.length) {
      listWrap.replaceChildren(el('div', { class: 'empty-state' }, [
        icon('history', 'icon icon-lg'),
        el('h3', { text: 'No matching history' }),
        el('p', { text: 'Pages you visit will appear here grouped by day.' })
      ]));
      return;
    }

    const groups = { Today: [], Yesterday: [], Earlier: [] };
    for (const h of entries) groups[bucketOf(h.timestamp)].push(h);

    const sections = [];
    for (const [label, list] of Object.entries(groups)) {
      if (!list.length) continue;
      sections.push(el('section', { class: 'hist-group' }, [
        el('h2', { text: `${label} (${list.length})` }),
        ...list.map(h =>
          el('div', { class: 'hist-row', onClick: () => B.tabs.open(h.url, false) }, [
            brandBadge(h.url, h.title, 36),
            el('div', { class: 'hist-meta' }, [
              el('strong', { text: h.title || h.domain }),
              el('span', { text: h.url })
            ]),
            el('span', { class: 'badge', text: timeAgo(h.timestamp) }),
            el('button', {
              class: 'btn-ghost',
              type: 'button',
              title: 'Delete entry',
              onClick: async (e) => {
                e.stopPropagation();
                await B.history.deleteEntry(h.url);
                await load();
                toast('Removed from history');
              }
            }, [icon('trash')])
          ])
        )
      ]));
    }
    listWrap.replaceChildren(...sections);
  }

  async function load() {
    entries = await B.history.getHistory(query, filter).catch(() => []);
    render();
  }

  shell.append(header, el('div', { class: 'hist-bar' }, [searchIn, filterWrap]), listWrap);
  renderFilters();
  await load();
})();
