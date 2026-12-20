(async function() {
  'use strict';
  const { el, icon, toast, initTheme } = window.VeloqUI;
  const B = window.VeloqBridge;
  initTheme();

  let prefs = {};
  const app = document.getElementById('app');
  const shell = el('div', { class: 'ai-shell' });
  app.replaceChildren(shell);

  const providerBadge = el('span', { text: 'Ollama / Gemini / OpenAI' });
  const settingsBox = el('div', { class: 'ai-settings hidden' });
  const chatEl = el('div', { class: 'ai-chat' });
  const promptIn = el('textarea', { placeholder: 'Ask Veloq Copilot anything or summarize this page...' });

  const providerSel = el('select', {}, [
    el('option', { value: 'free', text: 'Free AI Mode (Google)' }),
    el('option', { value: 'ollama', text: 'Local Ollama (Free, Offline)' }),
    el('option', { value: 'gemini', text: 'Google Gemini API' }),
    el('option', { value: 'openai', text: 'OpenAI-Compatible API' })
  ]);
  const modelIn = el('input', { type: 'text', placeholder: 'e.g., llama3.2 / gemini-2.5-flash / gpt-4o-mini' });
  const keyIn = el('input', { type: 'password', placeholder: 'Paste API key (not needed for Ollama)' });
  const urlIn = el('input', { type: 'url', placeholder: 'Custom base URL (optional)' });

  settingsBox.append(
    el('div', { class: 'field-group' }, [el('label', { text: 'AI Provider' }), providerSel]),
    el('div', { class: 'field-group' }, [el('label', { text: 'Model Name' }), modelIn]),
    el('div', { class: 'field-group' }, [el('label', { text: 'API Key' }), keyIn]),
    el('div', { class: 'field-group' }, [el('label', { text: 'Base URL (Ollama / OpenAI)' }), urlIn]),
    el('button', {
      class: 'btn-primary',
      style: { width: '100%' },
      type: 'button',
      text: 'Save AI Settings',
      onClick: async () => {
        const provider = providerSel.value;
        const next = {aiProvider: provider};
        if (provider !== 'free') {
          next[provider + 'Model'] = modelIn.value.trim();
          next[provider + 'BaseUrl'] = urlIn.value.trim();
          if (provider !== 'ollama') next[provider + 'ApiKey'] = keyIn.value.trim();
        }
        if (!await B.prefs.set(next)) {
          toast('Could not save AI settings');
          return;
        }
        Object.assign(prefs, next);
        providerBadge.textContent = providerSel.selectedOptions[0].text;
        settingsBox.classList.add('hidden');
        toast('AI settings saved');
      }
    })
  );

  const head = el('header', { class: 'ai-head' }, [
    el('div', { style: { display: 'flex', alignItems: 'center', gap: '10px' } }, [
      icon('sparkles', 'icon icon-lg'),
      el('div', { class: 'ai-head-title' }, [el('strong', { text: 'Veloq AI Copilot' }), providerBadge])
    ]),
    el('div', { style: { display: 'flex', gap: '6px' } }, [
      el('button', {
        type: 'button',
        title: 'Open free Google AI Mode in a tab',
        text: 'AI Mode',
        onClick: () => B.tabs.open('https://www.google.com/search?udm=50', true)
      }),
      el('button', {
        type: 'button',
        title: 'Configure AI Provider',
        onClick: () => settingsBox.classList.toggle('hidden')
      }, [icon('settings')])
    ])
  ]);

  function addMsg(role, text) {
    const m = el('div', { class: 'msg ' + role, text });
    chatEl.appendChild(m);
    chatEl.scrollTop = chatEl.scrollHeight;
    return m;
  }

  async function sendPrompt(text, includeContext) {
    const q = String(text || '').trim();
    if (!q) return;
    addMsg('user', q);
    const thinking = addMsg('bot', 'Thinking...');
    let fullPrompt = q;
    if (includeContext) {
      try {
        const ctx = await B.ai.getContext();
        if (ctx && (ctx.title || ctx.text || ctx.snippet || ctx.content)) {
          fullPrompt = `Page Title: ${ctx.title || ''}\nURL: ${ctx.url || ''}\nContent:\n${ctx.text || ctx.snippet || ctx.content || ''}\n\nRequest: ${q}`;
        }
      } catch {}
    }
    try {
      const provider = prefs.aiProvider || 'free';
      const res = await B.ai.ask(fullPrompt, provider);
      thinking.textContent = res.response || 'The provider returned an empty response.';
    } catch (err) {
      thinking.textContent = 'Could not reach AI backend. Configure your API key in Settings or click "AI Mode" above.';
    }
  }

  const chips = el('div', { class: 'ai-chips' }, [
    el('button', { class: 'btn-pill', type: 'button', onClick: () => sendPrompt('Summarize this page in 5 clear bullet points.', true) }, [icon('sparkles'), el('span', { text: 'Summarize page' })]),
    ...[['hinglish', 'Explain in Hinglish'], ['youtube_digest', 'YouTube Video Digest']].map(
      ([task, label]) => el('button', {class: 'btn-pill', type: 'button', text: label,
        onClick: async () => {
          const {promptOrDigest} = await B.ai.getDigest(task);
          if (promptOrDigest === 'No active page loaded to analyze.') addMsg('bot', promptOrDigest);
          else await sendPrompt(promptOrDigest, false);
        }})),
    el('button', { class: 'btn-pill', type: 'button', text: 'Translate page', onClick: () => sendPrompt('Translate this page into ' + navigator.language + '.', true) }),
    el('button', { class: 'btn-pill', type: 'button', text: 'Key takeaways', onClick: () => sendPrompt('Extract the key takeaways from this page.', true) }),
    el('button', { class: 'btn-pill', type: 'button', text: 'Explain simply', onClick: () => sendPrompt('Explain this page in simple terms.', true) })
  ]);

  const composer = el('div', { class: 'ai-composer' }, [
    promptIn,
    el('button', {
      class: 'btn-primary',
      type: 'button',
      onClick: () => { const v = promptIn.value; promptIn.value = ''; sendPrompt(v, false); }
    }, [icon('send')])
  ]);

  promptIn.addEventListener('keydown', (e) => {
    if (e.key === 'Enter' && !e.shiftKey) {
      e.preventDefault();
      const v = promptIn.value; promptIn.value = '';
      sendPrompt(v, false);
    }
  });

  shell.append(head, chips, settingsBox, chatEl, composer);
  addMsg('bot', 'Hi! I am Veloq Copilot. Use the quick chips to summarize the active tab, configure Ollama/Gemini/OpenAI in Settings, or click "AI Mode" for free instant answers.');

  function loadProviderFields() {
    const p = providerSel.value;
    modelIn.value = prefs[p + 'Model'] || '';
    keyIn.value = prefs[p + 'ApiKey'] || '';
    urlIn.value = prefs[p + 'BaseUrl'] || '';
    modelIn.disabled = urlIn.disabled = p === 'free';
    keyIn.disabled = p === 'free' || p === 'ollama';
  }

  providerSel.addEventListener('change', loadProviderFields);
  prefs = (await B.prefs.get()) || {};
  providerSel.value = prefs.aiProvider || 'free';
  loadProviderFields();
  providerBadge.textContent = providerSel.selectedOptions[0]?.text || 'Free AI Mode';
  const params = new URLSearchParams(location.search);
  const tasks = {ask: 'Answer the question or explain this selection', summarize: 'Summarize',
    explain: 'Explain simply', hinglish: 'Explain in Hinglish', translate: 'Translate into ' + navigator.language};
  const task = params.get('task');
  if (Object.hasOwn(tasks, task) && params.get('text')) {
    history.replaceState(null, '', location.pathname);
    await sendPrompt(tasks[task] + '\n\n' + params.get('text'), false);
  }
})();
