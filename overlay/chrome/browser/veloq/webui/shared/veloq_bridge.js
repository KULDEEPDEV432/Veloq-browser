(function(window) {
'use strict';

function formatDownloadEntry(d) {
  let domain = '';
  try {
    if (d.url)
      domain = new URL(d.url).hostname;
  } catch {
  }

  let category = 'Documents';
  const name = (d.fileName || '').toLowerCase();
  if (/\.(exe|msi|pkg|dmg|deb|rpm|appx)$/.test(name))
    category = 'Installers';
  else if (/\.(zip|tar|gz|7z|rar|bz2)$/.test(name))
    category = 'Archives';
  else if (/\.(png|jpe?g|gif|webp|svg|bmp)$/.test(name))
    category = 'Images';
  else if (/\.(mp4|mkv|webm|avi|mov)$/.test(name))
    category = 'Videos';

  // Normalize state to match UI expectations
  let state = d.state;
  if (state === 'complete')
    state = 'completed';

  return {
    id: d.id,
    fileName: d.fileName,
    totalBytes: Number(d.totalBytes || 0),
    receivedBytes: Number(d.receivedBytes || 0),
    state: state,
    path: d.targetPath || '',
    category: category,
    domain: domain,
    url: d.url || '',
    mimeType: d.mimeType || ''
  };
}

function formatHistoryEntry(h) {
  let domain = 'localhost';
  try {
    if (h.url)
      domain = new URL(h.url).hostname;
  } catch {
  }

  return {
    id: h.id || h.url,
    url: h.url,
    title: h.title || h.url,
    domain: domain,
    timestamp: Number(h.lastVisitTimeMs),
    visitCount: h.visitCount
  };
}

function formatShieldStats(stats) {
  const bytesSaved = Number(stats.bytesSaved || 0);
  return {
    adsBlocked: Number(stats.adsBlocked || 0),
    trackersBlocked: Number(stats.trackersBlocked || 0),
    bytesSaved: bytesSaved,
    msSaved: Number(stats.msSaved || 0),
    fpNormalized: Number(stats.fpNormalized || 0),
    clipboardBlocked: Number(stats.clipboardBlocked || 0),
    safepayPassed: Number(stats.safepayPassed || 0),
    shieldLevel: stats.shieldLevel,
    safepayEnabled: stats.safepayEnabled,
    mode: stats.mode || 'Auto'
  };
}

function clip(item) {
  return {
    ...item,
    type: item.category,
    timestamp: Number(item.timestampMs),
    expiresAt: item.expiresInSec > 0 ?
        Number(item.timestampMs) + item.expiresInSec * 1000 :
        null
  };
}

class VeloqNativeBridge extends EventTarget {
  constructor() {
    super();
    this.ready = this.connect();
    const result = (name, field) => async (...args) =>
        (await this.call(name, ...args))[field];
    const success = name => result(name, 'success');
    this.downloads = {
      getDownloads: async () =>
          (await this.call('getDownloads')).downloads.map(formatDownloadEntry),
      openFile: success('openDownload'),
      showInFolder: success('showInFolder'),
      cancel: success('cancelDownload'),
      pause: success('pauseDownload'),
      resume: success('resumeDownload'),
      clearFinished: success('clearFinishedDownloads'),
    };
    this.history = {
      getHistory: async (query = '', filter = 'All') => {
        const {entries} = await this.call('getHistory', query, 200);
        const items = entries.map(formatHistoryEntry);
        const day = new Date();
        if (filter === 'Yesterday')
          day.setDate(day.getDate() - 1);
        return ['Today', 'Yesterday'].includes(filter) ?
            items.filter(
                i => new Date(i.timestamp).toDateString() ===
                    day.toDateString()) :
            items;
      },
      deleteEntry: success('deleteHistoryUrl'),
      clearAll: success('clearRecentHistory'),
    };
    this.speedDial = {
      getShortcuts: result('getShortcuts', 'shortcuts'),
      addShortcut: ({title, url}) =>
          this.changeShortcuts('addShortcut', title, url),
      removeShortcut: id => this.changeShortcuts('removeShortcut', id),
      reorderShortcuts: ids => this.changeShortcuts('reorderShortcuts', ids),
    };
    this.clipVault = {
      getItems: async () => (await this.call('getClips')).items.map(clip),
      delete: success('deleteClip'),
      togglePin: success('togglePinClip'),
      copy: async id => {
        const item = (await this.clipVault.getItems()).find(c => c.id === id);
        if (!item)
          return '';
        if (item.type === 'link')
          return (await this.call('sanitizeAndCopyUrl', item.text)).cleanUrl;
        await navigator.clipboard.writeText(item.text);
        return item.text;
      },
      getScratchpad: result('getScratchpad', 'content'),
      saveScratchpad: success('saveScratchpad'),
      getSnippets: async () =>
          Object.entries((await this.call('getSnippets')).snippets)
              .map(([trigger,
                     expansion]) => ({trigger, expansion, label: trigger})),
      addSnippet: (trigger, expansion) =>
          success('saveSnippet')(trigger, expansion),
      deleteSnippet: success('deleteSnippet'),
    };
    this.news = {
      feed: result('getDiscoverFeed', 'articles'),
      weather: () => this.call('getWeather')
    };
    this.prefs = {
      get: result('getVeloqPrefs', 'prefs'),
      set: success('setVeloqPrefs')
    };
    this.perf = {
      getMode: async () => (await this.call('getAutopilotState')).state.mode,
      setMode: async mode =>
          (await this.call('setAutopilotMode', mode)).state.mode,
    };
    this.shield = {
      getStats: async () =>
          formatShieldStats((await this.call('getShieldStats')).stats),
      setMode: mode => this.perf.setMode(mode.toLowerCase()),
      setLevel: success('setShieldLevel'),
      setSafePay: success('setSafePayMode'),
      whitelist: success('whitelistDomain'),
      removeWhitelist: success('removeWhitelistedDomain'),
      getWhitelist: result('getWhitelistedDomains', 'domains'),
    };
    this.ai = {
      ask: (prompt, provider = '') => this.call('queryAi', provider, prompt),
      getContext: result('getActivePageContext', 'context'),
      getDigest: result('getPageDigest', 'prompt_or_digest')
    };
    this.command = {execute: success('executeBrowserAction')};
    this.tabs = {
      list: result('getOpenTabs', 'tabs'),
      switchTo: success('switchToTab'),
      close: success('closeTab'),
      open: success('openUrl')
    };
    this.bookmarks = {search: result('searchBookmarks', 'bookmarks')};
    this.workspaces = {
      list: result('getWorkspaces', 'workspaces'),
      save: success('saveCurrentAsWorkspace'),
      open: success('openWorkspace'),
      delete: success('deleteWorkspace')
    };
    this.system = {
      getMetrics: async () => Object.fromEntries(
          Object.entries(await this.call('getLiveSystemMetrics'))
              .map(([key, value]) => [key, Number(value)])),
      performance: () => this.call('getPerformanceStats'),
      sleep: result('sleepInactiveTabs', 'count'),
      capture: (save = false) => this.call('captureVisiblePage', save),
    };
    this.ocr = {triggerRegionOcr: result('triggerRegionOcr', 'result')};
    this.audio = {
      getTabAudioList: result('getTabAudioList', 'audios'),
      setGain: success('setTabAudioGain'),
      setMute: success('setTabAudioMute')
    };
  }

  async connect() {
    const bindings = await import('/veloq_features.mojom-webui.js');
    this.mojo = bindings.VeloqFeaturesHandler.getRemote();
    this.router = new bindings.VeloqFeaturesObserverCallbackRouter();
    this.router.onClipboardUpdated.addListener(
        items => this.emit('veloq_clipvault_updated', items.map(clip)));
    this.router.onDownloadsUpdated.addListener(
        items => this.emit(
            'veloq_downloads_updated', items.map(formatDownloadEntry)));
    this.router.onShieldStatsUpdated.addListener(
        stats => this.emit('veloq_shield_updated', formatShieldStats(stats)));
    this.router.onAutopilotStateChanged.addListener(state => {
      this.emit('veloq_perf_mode_changed', state.mode);
      this.emit('veloq_autopilot_state_changed', state);
    });
    this.router.onTabAudioChanged.addListener(
        items => this.emit('veloq_audio_changed', items));
    this.router.onOcrCompleted.addListener(
        result => this.emit('veloq_ocr_completed', result));
    this.mojo.setObserver(this.router.$.bindNewPipeAndPassRemote());
  }

  async call(method, ...args) {
    await this.ready;
    return this.mojo[method](...args);
  }

  async changeShortcuts(method, ...args) {
    const {success} = await this.call(method, ...args);
    if (success)
      this.emit('veloq_speeddial_updated', await this.speedDial.getShortcuts());
    return success;
  }

  emit(event, detail) {
    this.dispatchEvent(new CustomEvent(event, {detail}));
  }

  on(event, callback) {
    const listener = e => callback(e.detail);
    this.addEventListener(event, listener);
    return () => this.removeEventListener(event, listener);
  }
}

window.VeloqBridge = new VeloqNativeBridge();
})(window);
