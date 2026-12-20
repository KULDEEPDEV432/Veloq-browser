(async function() {
  'use strict';
  const { el, icon, brandBadge, formatBytes, toast, initTheme, buildThemeSwitcher } = window.VeloqUI;
  const B = window.VeloqBridge;
  initTheme();

  const FILTERS = ['All', 'In Progress', 'Completed', 'Documents', 'Images', 'Videos', 'Archives', 'Installers'];
  let allDownloads = [];
  let activeFilter = 'All';
  let query = '';

  const app = document.getElementById('app');
  const shell = el('div', { class: 'page-shell' });
  app.replaceChildren(shell);

  const countSub = el('p', { text: 'Manage your downloaded files' });
  const searchIn = el('input', { type: 'search', class: 'dl-search', placeholder: 'Search downloads...' });
  const filterWrap = el('div', { class: 'dl-filters' });
  const listWrap = el('div', { class: 'dl-list' });

  const header = el('header', { class: 'page-header' }, [
    el('div', { class: 'page-title-wrap' }, [
      el('div', { class: 'brand-mark' }, [icon('download')]),
      el('div', {}, [el('h1', { text: 'Downloads' }), countSub])
    ]),
    el('div', { style: { display: 'flex', gap: '8px', alignItems: 'center' } }, [
      buildThemeSwitcher(),
      el('button', {
        class: 'btn-danger btn-pill',
        type: 'button',
        onClick: async () => {
          await B.downloads.clearFinished();
          await load();
          toast('Cleared finished downloads');
        }
      }, [icon('trash'), el('span', { text: 'Clear Finished' })])
    ])
  ]);

  searchIn.addEventListener('input', () => { query = searchIn.value.trim().toLowerCase(); render(); });

  function renderFilters() {
    filterWrap.replaceChildren(...FILTERS.map(f =>
      el('button', {
        class: 'btn-pill' + (activeFilter === f ? ' active' : ''),
        type: 'button',
        text: f,
        onClick: () => { activeFilter = f; renderFilters(); render(); }
      })
    ));
  }

  function render() {
    const filtered = allDownloads.filter(d => {
      if (query && !((d.fileName || '').toLowerCase().includes(query) || (d.domain || '').toLowerCase().includes(query))) return false;
      if (activeFilter === 'All') return true;
      if (activeFilter === 'In Progress') return d.state === 'in_progress' || d.state === 'paused';
      if (activeFilter === 'Completed') return d.state === 'completed';
      return d.category === activeFilter;
    });

    countSub.textContent = `${allDownloads.length} total item(s) ? ${filtered.length} shown`;

    if (!filtered.length) {
      listWrap.replaceChildren(el('div', { class: 'empty-state' }, [
        icon('download', 'icon icon-lg'),
        el('h3', { text: 'No downloads here' }),
        el('p', { text: 'Files you download in Veloq Browser will appear live with progress bars and quick controls.' })
      ]));
      return;
    }

    listWrap.replaceChildren(...filtered.map(d => {
      const pct = d.totalBytes > 0 ? Math.min(100, Math.round((d.receivedBytes / d.totalBytes) * 100)) : (d.state === 'completed' ? 100 : 0);
      const badgeCls = d.state === 'completed' ? 'badge badge-success' : d.state === 'in_progress' ? 'badge' : 'badge badge-warn';
      const actions = [];
      if (d.state === 'in_progress') {
        actions.push(el('button', { type: 'button', onClick: () => B.downloads.pause(d.id) }, [icon('pause'), el('span', { text: 'Pause' })]));
        actions.push(el('button', { class: 'btn-danger', type: 'button', onClick: () => B.downloads.cancel(d.id) }, [icon('x'), el('span', { text: 'Cancel' })]));
      } else if (d.state === 'paused') {
        actions.push(el('button', { class: 'btn-primary', type: 'button', onClick: () => B.downloads.resume(d.id) }, [icon('play'), el('span', { text: 'Resume' })]));
        actions.push(el('button', { class: 'btn-danger', type: 'button', onClick: () => B.downloads.cancel(d.id) }, [icon('x')]));
      } else if (d.state === 'completed') {
        actions.push(el('button', { class: 'btn-primary', type: 'button', onClick: () => B.downloads.openFile(d.id) }, [icon('external'), el('span', { text: 'Open' })]));
        actions.push(el('button', { type: 'button', onClick: () => B.downloads.showInFolder(d.id) }, [icon('folder'), el('span', { text: 'Folder' })]));
      }

      return el('div', { class: 'dl-card' }, [
        brandBadge(d.url || d.fileName, d.category, 42),
        el('div', { class: 'dl-info' }, [
          el('strong', { text: d.fileName || 'Downloaded file' }),
          el('div', { class: 'dl-meta' }, [
            el('span', { class: badgeCls, text: d.state }),
            el('span', { text: d.category }),
            el('span', { text: d.totalBytes > 0 ? `${formatBytes(d.receivedBytes)} / ${formatBytes(d.totalBytes)}` : formatBytes(d.receivedBytes) }),
            d.domain ? el('span', { text: d.domain }) : null
          ]),
          d.state === 'in_progress' || d.state === 'paused' ? el('div', { class: 'dl-prog-track' }, [
            el('div', { class: 'dl-prog-fill', style: { width: pct + '%' } })
          ]) : null
        ]),
        el('div', { class: 'dl-actions' }, actions)
      ]);
    }));
  }

  async function load() {
    allDownloads = await B.downloads.getDownloads().catch(() => []);
    render();
  }

  B.on('veloq_downloads_updated', (items) => { allDownloads = items || []; render(); });

  shell.append(header, el('div', { class: 'dl-controls' }, [searchIn, filterWrap]), listWrap);
  renderFilters();
  await load();
})();
