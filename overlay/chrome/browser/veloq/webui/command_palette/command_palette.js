(async function() {
  'use strict';
  const { el, icon, brandBadge, toNavUrl, initTheme } = window.VeloqUI;
  const B = window.VeloqBridge;
  initTheme();

  const ACTIONS = [
    { id: 'toggle_ai_dock', title: 'Toggle AI Copilot Panel', sub: 'Open or close Veloq AI side panel', ic: 'sparkles', run: () => B.command.execute('toggle_ai_dock') },
    { id: 'toggle_split_view', title: 'Toggle Split View', sub: 'View two websites side by side', ic: 'split', run: () => B.command.execute('toggle_split_view') },
    { id: 'toggle_zen_mode', title: 'Toggle Zen Mode', sub: 'Distraction-free browsing', ic: 'layers', run: () => B.command.execute('toggle_zen_mode') },
    { id: 'toggle_clipvault', title: 'Open ClipVault & Notes', sub: 'Clipboard history, scratchpad & OCR', ic: 'clipboard', run: () => B.command.execute('toggle_clipvault') },
    { id: 'sleep_tabs', title: 'Sleep Inactive Tabs', sub: 'Free RAM from background tabs now', ic: 'zap', run: () => B.system.sleep() },
    { id: 'capture', title: 'Capture Page Screenshot', sub: 'Save visible page as PNG to Downloads', ic: 'camera', run: () => B.system.capture(true) },
    { id: 'open_downloads', title: 'Open Downloads', sub: 'Ctrl+J', ic: 'download', run: () => B.command.execute('open_downloads') },
    { id: 'open_history', title: 'Open History', sub: 'Ctrl+H', ic: 'history', run: () => B.command.execute('open_history') },
    { id: 'new_incognito', title: 'New Private Window', sub: 'Open Incognito browser window', ic: 'shield', run: () => B.command.execute('new_incognito') },
    { id: 'open_settings', title: 'Browser Settings', sub: 'Configure Veloq & Chromium settings', ic: 'settings', run: () => B.command.execute('open_settings') },
    { id: 'toggle_shield', title: 'Toggle Shield', sub: 'Enable/disable Veloq Shield protection', ic: 'shield', run: async () => { const stats = await B.shield.getStats(); await B.shield.setLevel(stats.shieldLevel === 0 ? 1 : 0); } },
    { id: 'toggle_pomodoro', title: 'Toggle Pomodoro', sub: '25-minute focus session', ic: 'timer', run: () => B.command.execute('toggle_pomodoro') },
    { id: 'close_duplicate_tabs', title: 'Close Duplicate Tabs', sub: 'Remove tabs with duplicate URLs', ic: 'copy', run: async () => { const tabs = await B.tabs.list().catch(() => []); const seen = new Set(); for (const t of tabs) { if (seen.has(t.url)) { await B.tabs.close(t.tabId).catch(() => {}); } else { seen.add(t.url); } } } },
    { id: 'mute_all_tabs', title: 'Mute All Tabs', sub: 'Silence every audible tab', ic: 'volume-x', run: async () => { const audios = await B.audio.getTabAudioList().catch(() => []); for (const a of audios) { if (!a.muted) { await B.audio.setMute(a.tabId !== undefined ? a.tabId : a.tab_id, true).catch(() => {}); } } } }
  ];

  let tabs = [];
  let items = [];
  let selected = 0;

  const app = document.getElementById('app');
  const input = el('input', { type: 'search', placeholder: 'Type a command, switch tab, search web, or calculate (e.g. 42*18)...', autofocus: true });
  const listEl = el('div', { class: 'cp-list' });

  const card = el('div', { class: 'cp-card' }, [
    el('div', { class: 'cp-head' }, [
      el('div', { class: 'brand-mark', style: { width: '28px', height: '28px', fontSize: '14px' }, text: 'V' }),
      input,
      el('span', { class: 'badge', text: 'ESC' })
    ]),
    listEl,
    el('div', { class: 'cp-foot' }, [
      el('span', { text: '?? Navigate ? Enter Run ? Esc Close' }),
      el('span', { text: 'Veloq Command Palette' })
    ])
  ]);
  app.replaceChildren(card);

  function safeCalc(expr) {
    const clean = expr.trim();
    if (!/^[0-9+\-*/().%\s]+$/.test(clean) || !/[+\-*/%]/.test(clean)) return null;
    try {
      const val = Function('"use strict"; return (' + clean + ')')();
      if (typeof val === 'number' && Number.isFinite(val)) return String(val);
    } catch {}
    return null;
  }

  async function runAndClose(fn) {
    try { await fn(); } catch {}
    try { await B.command.execute('close_palette'); } catch {}
  }

  async function buildItems() {
    const q = input.value.trim();
    const ql = q.toLowerCase();
    const out = [];

    const calcVal = safeCalc(q);
    if (calcVal !== null) {
      out.push({
        kind: 'Calc',
        title: `${q} = ${calcVal}`,
        sub: 'Click or press Enter to copy result',
        ic: 'sparkles',
        run: () => navigator.clipboard.writeText(calcVal)
      });
    }

    for (const t of tabs) {
      if (!ql || (t.title || '').toLowerCase().includes(ql) || (t.url || '').toLowerCase().includes(ql)) {
        out.push({
          kind: t.isActive ? 'Active Tab' : 'Tab',
          title: t.title || t.url,
          sub: t.url,
          url: t.url,
          closeId: t.tabId ?? t.id,
          run: () => B.tabs.switchTo(t.tabId ?? t.id)
        });
      }
    }

    for (const act of ACTIONS) {
      if (!ql || act.title.toLowerCase().includes(ql) || act.sub.toLowerCase().includes(ql)) {
        out.push({ kind: 'Action', title: act.title, sub: act.sub, ic: act.ic, run: act.run });
      }
    }

    if (q.length >= 2) {
      const [bms, hist] = await Promise.all([
        B.bookmarks.search(q).catch(() => []),
        B.history.getHistory(q, 'All').catch(() => [])
      ]);
      for (const bm of (bms || []).slice(0, 4)) {
        out.push({ kind: 'Bookmark', title: bm.title || bm.url, sub: bm.url, url: bm.url, run: () => B.tabs.open(bm.url, true) });
      }
      for (const h of (hist || []).slice(0, 4)) {
        out.push({ kind: 'History', title: h.title || h.url, sub: h.url, url: h.url, run: () => B.tabs.open(h.url, true) });
      }
      out.push({ kind: 'AI Mode', title: `Ask Google AI Mode: "${q}"`, sub: 'Open instant AI answer in new tab', ic: 'sparkles', run: () => B.tabs.open(toNavUrl(q, 'aimode'), true) });
      out.push({ kind: 'Web', title: `Search Google for "${q}"`, sub: 'Open in new tab', ic: 'search', run: () => B.tabs.open(toNavUrl(q, 'google'), true) });
    }

    items = out.slice(0, 16);
    selected = 0;
    render();
  }

  function render() {
    listEl.replaceChildren(...items.map((it, i) => {
      const lead = it.url ? brandBadge(it.url, it.title, 30) : el('div', { class: 'badge', style: { width: '30px', height: '30px', justifyContent: 'center', padding: '0' } }, [icon(it.ic || 'command')]);
      const row = el('button', {
        class: 'cp-item' + (i === selected ? ' selected' : ''),
        type: 'button',
        onClick: () => runAndClose(it.run)
      }, [
        lead,
        el('div', { class: 'cp-text' }, [
          el('strong', { text: it.title }),
          el('span', { text: it.sub || '' })
        ]),
        el('span', { class: 'badge', text: it.kind }),
        it.closeId !== undefined ? el('button', {
          class: 'btn-ghost',
          type: 'button',
          title: 'Close tab',
          onClick: async (e) => {
            e.stopPropagation();
            await B.tabs.close(it.closeId);
            tabs = await B.tabs.list().catch(() => []);
            await buildItems();
          }
        }, [icon('x')]) : null
      ]);
      return row;
    }));
  }

  input.addEventListener('input', buildItems);
  window.addEventListener('keydown', (e) => {
    if (e.key === 'Escape' || (e.ctrlKey && !e.shiftKey && !e.altKey && e.code === 'KeyK')) {
      e.preventDefault();
      if (!e.repeat) B.command.execute('close_palette');
    }
    else if (e.key === 'ArrowDown') { e.preventDefault(); selected = (selected + 1) % Math.max(1, items.length); render(); }
    else if (e.key === 'ArrowUp') { e.preventDefault(); selected = (selected - 1 + Math.max(1, items.length)) % Math.max(1, items.length); render(); }
    else if (e.key === 'Enter' && items[selected]) { e.preventDefault(); runAndClose(items[selected].run); }
  });

  tabs = await B.tabs.list().catch(() => []);
  await buildItems();
  input.focus();
})();
