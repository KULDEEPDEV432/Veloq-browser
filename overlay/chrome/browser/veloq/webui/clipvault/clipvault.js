(async function() {
  'use strict';
  const { el, icon, timeAgo, toast, initTheme } = window.VeloqUI;
  const B = window.VeloqBridge;
  initTheme();

  let tab = 'clips';
  let clips = [];
  let snippets = [];
  let scratch = '';
  let ocrText = '';

  const app = document.getElementById('app');
  const shell = el('div', { class: 'cv-shell' });
  app.replaceChildren(shell);

  const tabsEl = el('div', { class: 'cv-tabs' });
  const bodyEl = el('div', { class: 'cv-body' });

  const header = el('div', { style: { display: 'flex', alignItems: 'center', justifyContent: 'space-between' } }, [
    el('div', { style: { display: 'flex', alignItems: 'center', gap: '10px' } }, [
      el('div', { class: 'brand-mark' }, [icon('clipboard')]),
      el('strong', { style: { fontSize: '16px' }, text: 'ClipVault & Drop' })
    ]),
    el('button', {
      class: 'btn-primary btn-pill',
      type: 'button',
      onClick: async () => {
        toast('Running OCR capture...');
        const res = await B.ocr.triggerRegionOcr().catch(() => null);
        ocrText = (res && (res.text || res.extractedText)) || 'OCR finished.';
        tab = 'snippets';
        renderTabs();
        renderBody();
      }
    }, [icon('scan'), el('span', { text: 'OCR' })])
  ]);

  function renderTabs() {
    tabsEl.replaceChildren(...[
      { id: 'clips', label: 'Clipboard' },
      { id: 'notes', label: 'Scratchpad' },
      { id: 'snippets', label: 'Snippets & OCR' }
    ].map(t => el('button', {
      class: 'btn-pill' + (tab === t.id ? ' active' : ''),
      type: 'button',
      text: t.label,
      onClick: () => { tab = t.id; renderTabs(); renderBody(); }
    })));
  }

  function renderBody() {
    if (tab === 'clips') {
      if (!clips.length) {
        bodyEl.replaceChildren(el('div', { class: 'empty-state' }, [
          icon('clipboard', 'icon icon-lg'),
          el('h3', { text: 'Clipboard is empty' }),
          el('p', { text: 'Copy any text or link and it will appear here automatically.' })
        ]));
        return;
      }
      bodyEl.replaceChildren(...clips.map(c =>
        el('div', { class: 'clip-card' }, [
          el('div', { class: 'clip-text', text: c.text }),
          el('div', { class: 'clip-foot' }, [
            el('span', { class: 'badge', text: (c.type || 'text') + ' ? ' + timeAgo(c.timestamp) }),
            el('div', { style: { display: 'flex', gap: '5px' } }, [
              el('button', { class: c.pinned ? 'btn-primary' : '', type: 'button', onClick: async () => { await B.clipVault.togglePin(c.id); await load(); } }, [icon('pin')]),
              el('button', { type: 'button', onClick: async () => { await B.clipVault.copy(c.id); toast('Copied!'); } }, [icon('copy')]),
              el('button', { class: 'btn-danger', type: 'button', onClick: async () => { await B.clipVault.delete(c.id); await load(); } }, [icon('trash')])
            ])
          ])
        ])
      ));
    } else if (tab === 'notes') {
      const area = el('textarea', { class: 'scratch-area', value: scratch, placeholder: 'Write quick notes here ? saved automatically to your Veloq profile...' });
      let saveT = null;
      area.addEventListener('input', () => {
        scratch = area.value;
        clearTimeout(saveT);
        saveT = setTimeout(async () => { await B.clipVault.saveScratchpad(scratch); toast('Note saved'); }, 500);
      });
      bodyEl.replaceChildren(area);
    } else {
      const trigIn = el('input', { type: 'text', placeholder: 'Trigger (e.g. /email)' });
      const expIn = el('input', { type: 'text', placeholder: 'Expansion text...' });
      const items = [
        ocrText ? el('div', { class: 'clip-card' }, [
          el('strong', { text: 'Latest OCR Result' }),
          el('div', { class: 'clip-text', style: { marginTop: '6px' }, text: ocrText }),
          el('button', { class: 'btn-primary btn-pill', type: 'button', onClick: () => { navigator.clipboard.writeText(ocrText); toast('OCR copied'); } }, [icon('copy'), el('span', { text: 'Copy OCR' })])
        ]) : null,
        el('div', { class: 'clip-card', style: { display: 'flex', flexDirection: 'column', gap: '8px' } }, [
          el('strong', { text: 'Add Reusable Snippet' }),
          trigIn, expIn,
          el('button', {
            class: 'btn-primary',
            type: 'button',
            text: 'Save Snippet',
            onClick: async () => {
              if (!trigIn.value.trim() || !expIn.value.trim()) return;
              await B.clipVault.addSnippet(trigIn.value.trim(), expIn.value.trim());
              trigIn.value = ''; expIn.value = '';
              await load();
              toast('Snippet saved');
            }
          })
        ]),
        ...snippets.map(s => el('div', { class: 'clip-card' }, [
          el('div', { class: 'clip-foot' }, [
            el('strong', { text: s.trigger }),
            el('div', { style: { display: 'flex', gap: '6px' } }, [
              el('button', { type: 'button', onClick: () => { navigator.clipboard.writeText(s.expansion); toast('Copied'); } }, [icon('copy')]),
              el('button', { class: 'btn-danger', type: 'button', onClick: async () => { await B.clipVault.deleteSnippet(s.trigger); await load(); } }, [icon('trash')])
            ])
          ]),
          el('div', { class: 'soft', style: { marginTop: '6px', fontSize: '12.5px' }, text: s.expansion })
        ]))
      ];
      bodyEl.replaceChildren(...items.filter(Boolean));
    }
  }

  async function load() {
    [clips, snippets, scratch] = await Promise.all([
      B.clipVault.getItems().catch(() => []),
      B.clipVault.getSnippets().catch(() => []),
      B.clipVault.getScratchpad().catch(() => '')
    ]);
    renderBody();
  }

  B.on('veloq_clipvault_updated', (items) => { clips = items || []; if (tab === 'clips') renderBody(); });
  B.on('veloq_ocr_completed', (res) => { ocrText = (res && (res.text || res.extractedText)) || ''; tab = 'snippets'; renderTabs(); renderBody(); });

  shell.append(header, tabsEl, bodyEl);
  renderTabs();
  await load();
})();
