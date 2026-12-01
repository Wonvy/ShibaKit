(() => {
  'use strict';

  const ICONS = {
    features: '<path d="M2.5 7.5L8 2.5l5.5 5v5.5a1 1 0 0 1-1 1h-3V9.5h-3V14h-3a1 1 0 0 1-1-1V7.5z"/>',
    preferences: '<path d="M9.6 2.2l.4 1.3a4.6 4.6 0 0 1 1.2.7l1.3-.4 1 1.7-1 .9a4.6 4.6 0 0 1 0 1.4l1 .9-1 1.7-1.3-.4a4.6 4.6 0 0 1-1.2.7l-.4 1.3h-2l-.4-1.3a4.6 4.6 0 0 1-1.2-.7l-1.3.4-1-1.7 1-.9a4.6 4.6 0 0 1 0-1.4l-1-.9 1-1.7 1.3.4a4.6 4.6 0 0 1 1.2-.7l.4-1.3h2z"/><circle cx="8.6" cy="7.8" r="1.9"/>',
    notes: '<path d="M3.5 2.5h9a1 1 0 0 1 1 1v7.2L10.2 14H3.5a1 1 0 0 1-1-1v-9.5a1 1 0 0 1 1-1z"/><path d="M10 14v-3.5h3.5M5 6h6M5 8.8h4"/>',
    doubleClick: '<path d="M5 13V6.5a1.5 1.5 0 0 1 1.5-1.5h6M9.5 2.5L12.5 5l-3 2.5"/>',
    quickFolders: '<path d="M5.5 2.5h5l-.8 4 2.3 2v1.5H8.5V14h-1V10H4V8.5l2.3-2-.8-4z"/>',
    boxAppearance: '<rect x="2.2" y="2.5" width="5" height="5" rx="1"/><rect x="8.8" y="2.5" width="5" height="5" rx="1"/><rect x="2.2" y="9" width="5" height="5" rx="1"/><rect x="8.8" y="9" width="5" height="5" rx="1"/>',
    quickFind: '<circle cx="7" cy="7" r="4.3"/><path d="M10.2 10.2L13.8 13.8"/>',
    tabs: '<path d="M2 5.5A1.5 1.5 0 0 1 3.5 4H7l1 1.5h4.5A1.5 1.5 0 0 1 14 7v5.5A1.5 1.5 0 0 1 12.5 14h-9A1.5 1.5 0 0 1 2 12.5v-7z"/>',
    contextMenus: '<path d="M3 4.5h10M3 8h10M3 11.5h7"/>',
    explorerEntries: '<path d="M2 4.5h5l1.3 1.5H14v6.5a1 1 0 0 1-1 1H3a1 1 0 0 1-1-1v-8z"/>',
    eye: '<path d="M1.8 8s2.4-4 6.2-4 6.2 4 6.2 4-2.4 4-6.2 4-6.2-4-6.2-4z"/><circle cx="8" cy="8" r="1.8"/>',
    eyeOff: '<path d="M2.2 2.2l11.6 11.6M4.2 5.2C2.7 6.3 1.8 8 1.8 8s2.4 4 6.2 4c1.2 0 2.3-.3 3.2-.8M6.5 4.2c.5-.1 1-.2 1.5-.2 3.8 0 6.2 4 6.2 4s-.7 1.2-1.8 2.2"/>',
    edit: '<path d="M11.3 2.7l2 2-7.5 7.5-2.6.6.6-2.6 7.5-7.5z"/>',
    refresh: '<path d="M13.2 7.5a5.2 5.2 0 1 1-1.3-3.4M13.5 2.5v2.8h-2.8"/>',
    list: '<path d="M4.5 4.5h9M4.5 8h9M4.5 11.5h9M2 4.5h.5M2 8h.5M2 11.5h.5"/>',
    grid: '<rect x="2.2" y="2.2" width="4.8" height="4.8" rx="1"/><rect x="9" y="2.2" width="4.8" height="4.8" rx="1"/><rect x="2.2" y="9" width="4.8" height="4.8" rx="1"/><rect x="9" y="9" width="4.8" height="4.8" rx="1"/>',
    chevronRight: '<path d="M6 3.5l4.5 4.5L6 12.5"/>',
    chevronDown: '<path d="M3.5 6l4.5 4.5L12.5 6"/>',
    up: '<path d="M3.5 10L8 5.5l4.5 4.5"/>',
    down: '<path d="M3.5 6L8 10.5 12.5 6"/>',
    folderSvg: '<path fill="#F4B400" stroke="none" d="M1.5 4.2A1.2 1.2 0 0 1 2.7 3h3.6l1.4 1.5h5.6a1.2 1.2 0 0 1 1.2 1.2v6.6a1.2 1.2 0 0 1-1.2 1.2H2.7a1.2 1.2 0 0 1-1.2-1.2V4.2z"/>'
  };

  function svgIcon(name, size = 16) {
    return `<svg viewBox="0 0 16 16" width="${size}" height="${size}" fill="none" stroke="currentColor" stroke-width="1.45" stroke-linecap="round" stroke-linejoin="round">${ICONS[name] || ''}</svg>`;
  }

  const NAV_ITEMS = [
    { page: 'features', label: '功能总览', title: '功能总览', sub: '一键开关立即生效 · 开启功能后左侧显示对应参数菜单', group: 0 },
    { page: 'preferences', label: '通用设置', title: '通用设置', sub: '', group: 0 },
    { page: 'notes', label: '目录备注', title: '文件夹备注', sub: '', group: 1, conditional: true },
    { page: 'doubleClick', label: '双击导航', title: '双击空白处导航', sub: '', group: 1, conditional: true },
    { page: 'quickFolders', label: '中键定位', title: '中键快速定位', sub: '', group: 1, conditional: true },
    { page: 'boxAppearance', label: '桌面盒子', title: '桌面盒子', sub: '', group: 1, conditional: true },
    { page: 'quickFind', label: '快捷搜索', title: '快捷搜索', sub: '', group: 1, conditional: true },
    { page: 'tabs', label: '多标签栏', title: '资源管理器多标签（Windows 10）', sub: '', group: 1, conditional: true },
    { page: 'contextMenus', label: '右键菜单', title: '右键菜单管理', sub: '', group: 2 },
    { page: 'explorerEntries', label: '入口管理', title: '文件夹入口管理', sub: '', group: 2 }
  ];

  const SCENES = [
    { key: 'file', label: '所有文件' },
    { key: 'extension', label: '指定文件扩展名' },
    { key: 'folder', label: '文件夹' },
    { key: 'folderBackground', label: '文件夹空白处' },
    { key: 'drive', label: '驱动器' },
    { key: 'desktop', label: '桌面空白处' },
    { key: 'new', label: '新建' },
    { key: 'sendTo', label: '发送到' },
    { key: 'openWith', label: '打开方式' }
  ];

  const state = {
    version: '',
    arch: 'x64',
    page: 'features',
    theme: { mode: 'system', dark: false, highContrast: false, mica: true, accentHex: '#0067C0' },
    language: { choice: 0, customName: '', strings: {} },
    settings: null,
    update: { state: 'idle', busy: false, installing: false, status: '', available: null },
    quick: { pins: [], history: [], pinLimit: 64, historyLimit: 20, selectedPin: -1, selectedHistory: -1 },
    ctx: {
      scene: 'file',
      extension: '.txt',
      preview: false,
      loading: false,
      stageText: '',
      search: '',
      tab: 'originals',
      enabled: false,
      originals: [],
      commands: [],
      expanded: new Set(),
      selectedOriginal: -1,
      selectedCommand: -1,
      extensionsCache: null
    },
    entries: {
      surface: 'thisPc',
      removedView: false,
      iconView: false,
      items: [],
      collapsed: [false, false, false],
      selectedUid: ''
    }
  };

  let nextRpcId = 1;
  const pendingRpc = new Map();

  function rpc(method, params = {}) {
    return new Promise((resolve, reject) => {
      if (!window.chrome || !window.chrome.webview) {
        reject(new Error('WebView2 bridge unavailable'));
        return;
      }
      const id = nextRpcId++;
      pendingRpc.set(id, { resolve, reject });
      window.chrome.webview.postMessage({ id, method, params });
    });
  }

  function t(key, ...args) {
    let text = (state.language.strings && state.language.strings[key]) || key;
    for (let i = 0; i < args.length; i++) {
      text = text.replace(`{${i}}`, String(args[i]));
    }
    return text;
  }

  function esc(str) {
    return String(str ?? '')
      .replace(/&/g, '&amp;')
      .replace(/</g, '&lt;')
      .replace(/>/g, '&gt;')
      .replace(/"/g, '&quot;');
  }

  function toast(message, kind = 'info') {
    const host = document.getElementById('toastHost');
    const el = document.createElement('div');
    el.className = `toast ${kind}`;
    el.textContent = message;
    host.appendChild(el);
    setTimeout(() => {
      el.style.opacity = '0';
      setTimeout(() => el.remove(), 180);
    }, 3200);
  }

  function hexLuminance(hex) {
    const m = /^#?([a-f\d]{2})([a-f\d]{2})([a-f\d]{2})$/i.exec(hex || '');
    if (!m) return 0.3;
    const [r, g, b] = [parseInt(m[1], 16), parseInt(m[2], 16), parseInt(m[3], 16)].map(v => {
      v /= 255;
      return v <= 0.03928 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4);
    });
    return 0.2126 * r + 0.7152 * g + 0.0722 * b;
  }

  function applyTheme(theme) {
    state.theme = theme;
    const root = document.documentElement;
    root.dataset.theme = theme.dark ? 'dark' : 'light';
    root.dataset.mica = theme.mica ? 'true' : 'false';
    if (!theme.highContrast && theme.accentHex) {
      root.style.setProperty('--accent', theme.accentHex);
      root.style.setProperty('--accent-hover', theme.accentHex);
      const lum = hexLuminance(theme.accentHex);
      root.style.setProperty('--on-accent', lum > 0.42 ? '#08141e' : '#ffffff');
      const m = /^#?([a-f\d]{2})([a-f\d]{2})([a-f\d]{2})$/i.exec(theme.accentHex);
      if (m) {
        root.style.setProperty('--accent-soft', `rgba(${parseInt(m[1], 16)}, ${parseInt(m[2], 16)}, ${parseInt(m[3], 16)}, ${theme.dark ? 0.18 : 0.12})`);
      }
    } else {
      root.style.removeProperty('--accent');
      root.style.removeProperty('--accent-hover');
      root.style.removeProperty('--on-accent');
      root.style.removeProperty('--accent-soft');
    }
  }

  function isFeatureEnabled(page) {
    const s = state.settings;
    if (!s) return true;
    switch (page) {
      case 'notes': return !!s.notes;
      case 'doubleClick': return !!s.doubleClickEnabled;
      case 'quickFolders': return !!s.quickFolders;
      case 'boxAppearance': return !!s.desktopGroups;
      case 'quickFind': return !!(s.quickFind && s.quickFind.enabled);
      case 'tabs': return !!s.tabsSupported && !!s.tabs;
      default: return true;
    }
  }

  function renderSidebar() {
    document.getElementById('brandSub').textContent = t('系统工具');
    document.getElementById('versionText').textContent = t('版本 {0} · x64', state.version);

    const nav = document.getElementById('navList');
    let lastGroup = 0;
    const html = [];
    for (const item of NAV_ITEMS) {
      if (item.page === 'tabs' && (!state.settings || !state.settings.tabsSupported)) continue;
      if (item.conditional && item.page !== state.page && !isFeatureEnabled(item.page)) continue;
      if (item.group !== lastGroup) {
        html.push('<div class="nav-divider"></div>');
        lastGroup = item.group;
      }
      const active = item.page === state.page ? 'active' : '';
      html.push(`
        <button class="nav-item ${active}" data-page="${item.page}" type="button" role="tab" aria-selected="${item.page === state.page}">
          ${svgIcon(item.page, 16)}
          <span class="nav-label">${esc(t(item.label))}</span>
        </button>`);
    }
    nav.innerHTML = html.join('');
    nav.querySelectorAll('.nav-item').forEach(btn => {
      btn.addEventListener('click', () => navigate(btn.dataset.page));
    });
    renderUpdateTrigger();
  }

  function renderUpdateTrigger() {
    const btn = document.getElementById('updateTrigger');
    const dot = document.getElementById('updateDot');
    const label = document.getElementById('updateBtnLabel');
    const u = state.update;
    btn.disabled = !!u.busy;
    dot.className = 'update-dot';
    if (u.available) dot.classList.add('available');
    else if (u.state === 'installedAuto') dot.classList.add('ready');
    label.textContent = u.status ? u.status.split('\n')[0] : t('检查更新');
    btn.title = u.status || t('检查更新');
  }

  function navigate(page) {
    if (page === 'tabs' && (!state.settings || !state.settings.tabsSupported)) page = 'features';
    state.page = page;
    renderSidebar();
    renderPage();
    if (page === 'quickFolders') loadQuickFolders();
    if (page === 'contextMenus') loadContextMenus();
    if (page === 'explorerEntries') loadExplorerEntries();
  }

  function renderPageHeader(item) {
    document.getElementById('pageTitle').textContent = t(item.title);
    document.getElementById('pageSubtitle').textContent = item.sub ? t(item.sub) : '';
    document.getElementById('pageHeaderActions').innerHTML = '';
  }

  function renderPage() {
    const item = NAV_ITEMS.find(n => n.page === state.page) || NAV_ITEMS[0];
    renderPageHeader(item);
    const content = document.getElementById('pageContent');
    content.classList.remove('page-enter');
    void content.offsetWidth;
    content.classList.add('page-enter');

    switch (state.page) {
      case 'features': renderFeaturesPage(content); break;
      case 'notes': renderNotesPage(content); break;
      case 'doubleClick': renderDoubleClickPage(content); break;
      case 'quickFolders': renderQuickFoldersPage(content); break;
      case 'boxAppearance': renderBoxAppearancePage(content); break;
      case 'quickFind': renderQuickFindPage(content); break;
      case 'tabs': renderTabsPage(content); break;
      case 'contextMenus': renderContextMenusPage(content); break;
      case 'explorerEntries': renderExplorerEntriesPage(content); break;
      case 'preferences': renderPreferencesPage(content); break;
    }
  }

  function switchHtml(id, checked, disabled = false) {
    return `<label class="switch"><input id="${id}" type="checkbox" ${checked ? 'checked' : ''} ${disabled ? 'disabled' : ''}><span class="switch-track"></span></label>`;
  }

  async function runAction(fn) {
    try {
      await fn();
    } catch (e) {
      toast(e && e.message ? e.message : t('操作未完成，请稍后重试。'), 'error');
    }
  }

  // 1. Features Overview
  function renderFeaturesPage(root) {
    const s = state.settings;
    const cards = [
      { page: 'notes', title: '文件夹备注', desc: '在文件夹右键菜单中添加、编辑和修复备注，关闭后保留已有备注。', checked: s.notes, visible: true,
        toggle: v => rpc('features.setNotes', { enabled: v }) },
      { page: 'doubleClick', title: '双击空白处导航', desc: '在资源管理器文件列表的空白处双击执行导航操作。', checked: s.doubleClickEnabled, visible: true,
        toggle: v => rpc('features.setDoubleClick', { enabled: v, preferred: s.doubleClickPreferred }) },
      { page: 'quickFolders', title: '中键快速定位', desc: '桌面与资源管理器中按中键，快速访问置顶、历史并支持复制或移动。', checked: s.quickFolders, visible: true,
        toggle: v => rpc('features.setQuickFolders', { enabled: v, dialogs: s.quickDialogs }) },
      { page: 'boxAppearance', title: '桌面盒子', desc: '在桌面用盒子分组收纳文件与文件夹，支持毛玻璃与样式自定义。', checked: s.desktopGroups, visible: true,
        toggle: v => rpc('features.setDesktopGroups', { enabled: v }) },
      { page: 'quickFind', title: '快捷搜索', desc: '键入名称或中文首字母，快速定位并打开文件或文件夹。', checked: s.quickFind.enabled, visible: true,
        toggle: v => rpc('features.setQuickFindMaster', { enabled: v }) },
      { page: 'tabs', title: '资源管理器多标签（Windows 10）', desc: '为 Windows 10 资源管理器增加标签栏，支持滚轮切换与中键关闭。', checked: s.tabs, visible: s.tabsSupported,
        toggle: v => rpc('features.setTabs', { enabled: v, preferNewTab: s.preferNewTab }) }
    ].filter(c => c.visible);

    root.innerHTML = `<div class="features-grid">${cards.map(c => `
      <div class="feature-card ${c.checked ? '' : 'is-off disabled-card'}" data-page="${c.page}">
        <div>
          <div class="feature-card-top">
            <div class="feature-badge">${svgIcon(c.page, 20)}</div>
            <div class="feature-card-head">
              <div class="feature-title">${esc(t(c.title))}</div>
              ${switchHtml(`feat_${c.page}`, c.checked)}
            </div>
          </div>
          <div class="feature-desc">${esc(t(c.desc))}</div>
        </div>
        <div class="feature-card-foot">
          <button class="btn btn-sm btn-ghost" data-edit="${c.page}" type="button" ${c.checked ? '' : 'disabled'}>${esc(t('编辑 →'))}</button>
        </div>
      </div>`).join('')}</div>`;

    cards.forEach(c => {
      const cardEl = root.querySelector(`.feature-card[data-page="${c.page}"]`);
      const input = document.getElementById(`feat_${c.page}`);
      const editBtn = root.querySelector(`button[data-edit="${c.page}"]`);
      input.addEventListener('click', e => e.stopPropagation());
      input.addEventListener('change', () => runAction(async () => {
        try {
          const updated = await c.toggle(input.checked);
          state.settings = updated;
          if (c.page === 'tabs' && updated.tabsStatus && updated.tabs && updated.tabsStatus.windows > 0 && updated.tabsStatus.visible === 0) {
            await showAlert(t('ShibaKit 多标签'), t('设置已保存，已打开的文件夹窗口尚未显示标签栏。\n请关闭后重新打开文件夹窗口。标签栏由这里的开关控制，无需在资源管理器菜单中勾选。\n仍未显示时，可复制诊断信息查看加载状态。'));
          }
        } catch (err) {
          input.checked = !input.checked;
          throw err;
        } finally {
          renderSidebar();
          renderPage();
        }
      }));
      editBtn.addEventListener('click', e => {
        e.stopPropagation();
        if (c.checked) navigate(c.page);
      });
      cardEl.addEventListener('click', () => {
        if (c.checked) navigate(c.page);
      });
    });
  }

  // 2. Notes Page
  function renderNotesPage(root) {
    const s = state.settings;
    const cmds = ['添加/编辑备注', '清除备注', '修复文件夹备注'];
    root.innerHTML = `
      <div class="stack">
        <div class="card">
          <div class="setting-row">
            <div class="setting-info">
              <div class="setting-title">${esc(t('文件夹备注'))}</div>
              <div class="setting-desc">${esc(t('开启后在文件夹右键菜单中显示所选备注命令。关闭功能只隐藏入口，已有备注会保留。'))}</div>
            </div>
            ${switchHtml('notesMaster', s.notes)}
          </div>
        </div>
        <div class="section-label">${esc(t('右键菜单命令'))}</div>
        <div class="card">
          ${cmds.map((title, op) => `
            <div class="setting-row">
              <div class="setting-info"><div class="setting-title">${esc(t(title))}</div></div>
              ${switchHtml(`noteCmd_${op}`, !s.noteHidden[op], !s.notes)}
            </div>`).join('')}
        </div>
        <div class="hint-banner muted">${esc(t('在资源管理器切换到详细信息视图，右键列标题并勾选“备注”即可直接查看文件夹备注。'))}</div>
        <div><button id="openCtxFromNotes" class="btn" type="button">${esc(t('右键菜单管理 →'))}</button></div>
      </div>`;

    document.getElementById('notesMaster').addEventListener('change', e => runAction(async () => {
      state.settings = await rpc('features.setNotes', { enabled: e.target.checked });
      renderSidebar();
      renderPage();
    }));
    cmds.forEach((_, op) => {
      document.getElementById(`noteCmd_${op}`).addEventListener('change', e => runAction(async () => {
        state.settings = await rpc('features.setNoteCommand', { op, hidden: !e.target.checked });
      }));
    });
    document.getElementById('openCtxFromNotes').addEventListener('click', () => navigate('contextMenus'));
  }

  // 3. DoubleClick Page
  function renderDoubleClickPage(root) {
    const s = state.settings;
    root.innerHTML = `
      <div class="stack">
        <div class="card">
          <div class="setting-row">
            <div class="setting-info">
              <div class="setting-title">${esc(t('双击空白处导航'))}</div>
              <div class="setting-desc">${esc(t('在资源管理器文件列表的空白处双击时触发，修改立即生效。'))}</div>
            </div>
            ${switchHtml('dblMaster', s.doubleClickEnabled)}
          </div>
        </div>
        <div class="section-label">${esc(t('双击空白处执行的动作'))}</div>
        <div class="radio-group">
          <label class="radio-card ${s.doubleClickPreferred === 'parent' ? 'selected' : ''}">
            <input type="radio" name="dblPref" value="parent" ${s.doubleClickPreferred === 'parent' ? 'checked' : ''} ${s.doubleClickEnabled ? '' : 'disabled'}>
            <span>${esc(t('返回上一级文件夹'))}</span>
          </label>
          <label class="radio-card ${s.doubleClickPreferred === 'back' ? 'selected' : ''}">
            <input type="radio" name="dblPref" value="back" ${s.doubleClickPreferred === 'back' ? 'checked' : ''} ${s.doubleClickEnabled ? '' : 'disabled'}>
            <span>${esc(t('后退到上一次浏览的位置'))}</span>
          </label>
        </div>
      </div>`;

    document.getElementById('dblMaster').addEventListener('change', e => runAction(async () => {
      state.settings = await rpc('features.setDoubleClick', { enabled: e.target.checked, preferred: state.settings.doubleClickPreferred });
      renderSidebar();
      renderPage();
    }));
    root.querySelectorAll('input[name="dblPref"]').forEach(radio => {
      radio.addEventListener('change', () => runAction(async () => {
        state.settings = await rpc('features.setDoubleClick', { enabled: state.settings.doubleClickEnabled, preferred: radio.value });
        renderPage();
      }));
    });
  }

  // 4. QuickFolders Page
  function renderQuickFoldersPage(root) {
    const s = state.settings;
    root.innerHTML = `
      <div class="stack">
        <div class="card">
          <div class="setting-row">
            <div class="setting-info">
              <div class="setting-title">${esc(t('中键快速定位'))}</div>
              <div class="setting-desc">${esc(t('桌面和资源管理器中均可使用，悬停展开子目录。选中项目后按中键支持复制或移动。'))}</div>
            </div>
            ${switchHtml('qfMaster', s.quickFolders)}
          </div>
          <div class="setting-row">
            <div class="setting-info"><div class="setting-title">${esc(t('同时支持文件与文件夹选择对话框'))}</div></div>
            ${switchHtml('qfDialogs', s.quickDialogs, !s.quickFolders)}
          </div>
          <div class="setting-row">
            <div class="setting-info"><div class="setting-title">${esc(t('支持管理员权限软件的文件对话框（需管理员授权）'))}</div></div>
            ${switchHtml('qfElevated', s.elevatedDialogs, !s.quickFolders || !s.quickDialogs)}
          </div>
        </div>
        <div class="dual-pane">
          <div class="card pane-card">
            <div class="pane-head">
              <span>${esc(t('置顶文件夹（最多 64 个）'))}</span>
              <span id="pinsCount" class="badge">0/64</span>
            </div>
            <div id="pinsList" class="pane-body"></div>
            <div class="pane-foot">
              <button id="qfAddPin" class="btn btn-sm btn-primary" type="button">${esc(t('添加…'))}</button>
              <button id="qfRemovePin" class="btn btn-sm" type="button" disabled>${esc(t('移除'))}</button>
              <button id="qfMoveUp" class="btn btn-sm" type="button" disabled>${esc(t('上移'))}</button>
              <button id="qfMoveDown" class="btn btn-sm" type="button" disabled>${esc(t('下移'))}</button>
            </div>
          </div>
          <div class="card pane-card">
            <div class="pane-head">
              <span>${esc(t('历史记录（最近 20 条）'))}</span>
              <span id="histCount" class="badge">0/20</span>
            </div>
            <div id="histList" class="pane-body"></div>
            <div class="pane-foot">
              <button id="qfPinSel" class="btn btn-sm" type="button" disabled>${esc(t('置顶所选'))}</button>
              <button id="qfClearHist" class="btn btn-sm btn-danger" type="button">${esc(t('清空历史…'))}</button>
            </div>
          </div>
        </div>
      </div>`;

    document.getElementById('qfMaster').addEventListener('change', e => runAction(async () => {
      state.settings = await rpc('features.setQuickFolders', { enabled: e.target.checked, dialogs: state.settings.quickDialogs });
      renderSidebar();
      renderPage();
      loadQuickFolders();
    }));
    document.getElementById('qfDialogs').addEventListener('change', e => runAction(async () => {
      state.settings = await rpc('features.setQuickFolders', { enabled: state.settings.quickFolders, dialogs: e.target.checked });
      renderPage();
      loadQuickFolders();
    }));
    document.getElementById('qfElevated').addEventListener('change', e => runAction(async () => {
      try {
        state.settings = await rpc('features.setElevatedDialog', { enabled: e.target.checked });
      } finally {
        renderPage();
        loadQuickFolders();
      }
    }));

    document.getElementById('qfAddPin').addEventListener('click', () => runAction(async () => {
      const res = await rpc('quick.addPin');
      if (!res.cancelled) { Object.assign(state.quick, res); renderQuickLists(); }
    }));
    document.getElementById('qfRemovePin').addEventListener('click', () => runAction(async () => {
      const item = state.quick.pins[state.quick.selectedPin];
      if (!item) return;
      Object.assign(state.quick, await rpc('quick.removePin', { path: item.path }));
      renderQuickLists();
    }));
    document.getElementById('qfMoveUp').addEventListener('click', () => runAction(async () => {
      const item = state.quick.pins[state.quick.selectedPin];
      if (!item || state.quick.selectedPin <= 0) return;
      Object.assign(state.quick, await rpc('quick.movePin', { path: item.path, direction: -1 }));
      state.quick.selectedPin--;
      renderQuickLists();
    }));
    document.getElementById('qfMoveDown').addEventListener('click', () => runAction(async () => {
      const item = state.quick.pins[state.quick.selectedPin];
      if (!item || state.quick.selectedPin >= state.quick.pins.length - 1) return;
      Object.assign(state.quick, await rpc('quick.movePin', { path: item.path, direction: 1 }));
      state.quick.selectedPin++;
      renderQuickLists();
    }));
    document.getElementById('qfPinSel').addEventListener('click', () => runAction(async () => {
      const item = state.quick.history[state.quick.selectedHistory];
      if (!item) return;
      Object.assign(state.quick, await rpc('quick.pinFromHistory', { path: item.path }));
      renderQuickLists();
    }));
    document.getElementById('qfClearHist').addEventListener('click', () => runAction(async () => {
      if (!await showConfirm(t('清空历史'), t('清空访问历史和访问次数？置顶文件夹将保留。'))) return;
      Object.assign(state.quick, await rpc('quick.clearHistory'));
      state.quick.selectedHistory = -1;
      renderQuickLists();
    }));
    renderQuickLists();
  }

  async function loadQuickFolders() {
    try {
      const res = await rpc('quick.list');
      Object.assign(state.quick, res);
      if (state.page === 'quickFolders') renderQuickLists();
    } catch (e) {
      toast(e.message, 'error');
    }
  }

  function renderQuickLists() {
    const pinsEl = document.getElementById('pinsList');
    const histEl = document.getElementById('histList');
    if (!pinsEl || !histEl) return;
    const q = state.quick;
    if (q.selectedPin >= q.pins.length) q.selectedPin = q.pins.length - 1;
    if (q.selectedHistory >= q.history.length) q.selectedHistory = q.history.length - 1;

    document.getElementById('pinsCount').textContent = `${q.pins.length}/${q.pinLimit}`;
    document.getElementById('histCount').textContent = `${q.history.length}/${q.historyLimit}`;

    const renderItems = (el, items, selectedIdx, emptyText, onSelect) => {
      if (!items.length) {
        el.innerHTML = `<div class="hint-banner muted" style="margin:6px">${esc(t(emptyText))}</div>`;
        return;
      }
      el.innerHTML = items.map((it, idx) => `
        <div class="list-row ${idx === selectedIdx ? 'selected' : ''}" data-idx="${idx}" title="${esc(it.path)}">
          ${it.iconUrl ? `<img class="row-icon" src="${esc(it.iconUrl)}" alt="">` : svgIcon('explorerEntries', 16)}
          <div class="row-main">
            <div class="row-title">${esc(it.name)}</div>
            <div class="row-sub">${esc(it.path)}</div>
          </div>
        </div>`).join('');
      el.querySelectorAll('.list-row').forEach(row => {
        const idx = Number(row.dataset.idx);
        row.addEventListener('click', () => onSelect(idx));
        row.addEventListener('dblclick', () => runAction(() => rpc('quick.openFolder', { path: items[idx].path })));
      });
    };

    renderItems(pinsEl, q.pins, q.selectedPin, '暂无置顶', idx => {
      q.selectedPin = idx;
      renderQuickLists();
    });
    renderItems(histEl, q.history, q.selectedHistory, '暂无历史记录', idx => {
      q.selectedHistory = idx;
      renderQuickLists();
    });

    document.getElementById('qfRemovePin').disabled = q.selectedPin < 0;
    document.getElementById('qfMoveUp').disabled = q.selectedPin <= 0;
    document.getElementById('qfMoveDown').disabled = q.selectedPin < 0 || q.selectedPin >= q.pins.length - 1;
    document.getElementById('qfPinSel').disabled = q.selectedHistory < 0;
    document.getElementById('qfClearHist').disabled = q.history.length === 0;
  }

  // 5. Box Appearance Page
  function renderBoxAppearancePage(root) {
    const s = state.settings;
    const b = Object.assign({}, s.boxStyle);
    root.innerHTML = `
      <div class="stack">
        <div class="card">
          <div class="setting-row">
            <div class="setting-info">
              <div class="setting-title">${esc(t('桌面盒子'))}</div>
              <div class="setting-desc">${esc(t('由 Windows 管理桌面图标。拖入盒子的桌面文件和文件夹会移到隐藏的 .desktop 目录。'))}</div>
            </div>
            <div style="display:flex;align-items:center;gap:12px;">
              <button id="manageBoxesBtn" class="btn btn-sm" type="button" ${s.desktopGroups ? '' : 'disabled'}>${esc(t('管理桌面盒子'))}</button>
              ${switchHtml('boxesMaster', s.desktopGroups)}
            </div>
          </div>
          <div class="setting-row">
            <div class="setting-info"><div class="setting-title">${esc(t('毛玻璃效果'))} (Acrylic)</div></div>
            ${switchHtml('boxGlass', b.glass)}
          </div>
          <div class="setting-row">
            <div class="setting-info"><div class="setting-title">${esc(t('投影'))}</div></div>
            ${switchHtml('boxShadow', b.shadow)}
          </div>
        </div>
        <div class="card">
          <div class="sliders-grid">
            <div class="slider-item">
              <div class="slider-head"><span>${esc(t('圆角'))}</span><span id="valRadius" class="slider-val">${b.radius} px</span></div>
              <input id="slRadius" class="range" type="range" min="0" max="20" value="${b.radius}">
            </div>
            <div class="slider-item">
              <div class="slider-head"><span>${esc(t('投影不透明度'))}</span><span id="valShadowOp" class="slider-val">${b.shadowOpacity}%</span></div>
              <input id="slShadowOp" class="range" type="range" min="0" max="100" value="${b.shadowOpacity}" ${b.shadow ? '' : 'disabled'}>
            </div>
            <div class="slider-item">
              <div class="slider-head"><span>${esc(t('投影模糊'))}</span><span id="valShadowBlur" class="slider-val">${b.shadowBlur} px</span></div>
              <input id="slShadowBlur" class="range" type="range" min="1" max="32" value="${b.shadowBlur}" ${b.shadow ? '' : 'disabled'}>
            </div>
            <div class="slider-item">
              <div class="slider-head"><span>${esc(t('垂直偏移'))}</span><span id="valShadowOff" class="slider-val">${b.shadowOffset} px</span></div>
              <input id="slShadowOff" class="range" type="range" min="0" max="20" value="${b.shadowOffset}" ${b.shadow ? '' : 'disabled'}>
            </div>
          </div>
        </div>
        <div class="section-label">${esc(t('预览'))}</div>
        <div class="box-preview-stage">
          <div id="previewBox" class="preview-box ${b.glass ? 'glass' : ''}">
            <div class="preview-box-header">
              <span>${esc(t('文档'))}</span>
              ${svgIcon('up', 12)}
            </div>
            <div class="preview-box-items">
              ${[t('文档'), t('下载'), t('桌面')].map(name => `
                <div class="preview-folder-chip">
                  ${svgIcon('folderSvg', 26)}
                  <span>${esc(name)}</span>
                </div>`).join('')}
            </div>
          </div>
        </div>
      </div>`;

    const slRadius = document.getElementById('slRadius');
    const slOp = document.getElementById('slShadowOp');
    const slBlur = document.getElementById('slShadowBlur');
    const slOff = document.getElementById('slShadowOff');
    const glassEl = document.getElementById('boxGlass');
    const shadowEl = document.getElementById('boxShadow');

    function currentStyle() {
      return {
        glass: glassEl.checked,
        shadow: shadowEl.checked,
        radius: Number(slRadius.value),
        opacity: b.opacity,
        shadowOpacity: Number(slOp.value),
        shadowBlur: Number(slBlur.value),
        shadowOffset: Number(slOff.value)
      };
    }

    function updatePreviewVisual(style) {
      document.getElementById('valRadius').textContent = `${style.radius} px`;
      document.getElementById('valShadowOp').textContent = `${style.shadowOpacity}%`;
      document.getElementById('valShadowBlur').textContent = `${style.shadowBlur} px`;
      document.getElementById('valShadowOff').textContent = `${style.shadowOffset} px`;
      [slOp, slBlur, slOff].forEach(el => { el.disabled = !style.shadow; });

      const box = document.getElementById('previewBox');
      box.classList.toggle('glass', style.glass);
      box.style.borderRadius = `${style.radius}px`;
      if (style.shadow && style.shadowOpacity > 0) {
        const alpha = (style.shadowOpacity / 100).toFixed(2);
        box.style.boxShadow = `0 ${style.shadowOffset}px ${style.shadowBlur}px rgba(0, 0, 0, ${alpha})`;
      } else {
        box.style.boxShadow = 'none';
      }
    }

    updatePreviewVisual(b);

    document.getElementById('boxesMaster').addEventListener('change', e => runAction(async () => {
      state.settings = await rpc('features.setDesktopGroups', { enabled: e.target.checked });
      renderSidebar();
      renderPage();
    }));
    document.getElementById('manageBoxesBtn').addEventListener('click', () => runAction(() => rpc('features.openDesktopGroupsManager')));

    [glassEl, shadowEl].forEach(el => el.addEventListener('change', () => runAction(async () => {
      const style = currentStyle();
      updatePreviewVisual(style);
      state.settings = await rpc('features.saveBoxStyle', style);
    })));

    [slRadius, slOp, slBlur, slOff].forEach(sl => {
      sl.addEventListener('input', () => {
        const style = currentStyle();
        updatePreviewVisual(style);
        rpc('features.previewBoxStyle', style).catch(() => {});
      });
      sl.addEventListener('change', () => runAction(async () => {
        const style = currentStyle();
        updatePreviewVisual(style);
        state.settings = await rpc('features.saveBoxStyle', style);
      }));
    });
  }

  // 6. QuickFind Page
  function renderQuickFindPage(root) {
    const q = state.settings.quickFind;
    root.innerHTML = `
      <div class="stack">
        <div class="hint-banner muted">${esc(t('输入名称或中文首字母显示候选菜单。更改立即保存，下次搜索生效。'))}</div>
        <div class="section-label">${esc(t('使用范围'))}</div>
        <div class="card">
          ${[
            ['qfBoxes', 'boxes', '桌面盒子'],
            ['qfLists', 'lists', '软件内列表与中键菜单'],
            ['qfExplorer', 'explorer', '桌面与资源管理器'],
            ['qfDialogs', 'dialogs', '系统打开、保存和文件夹窗口']
          ].map(([id, field, label]) => `
            <div class="setting-row">
              <div class="setting-info"><div class="setting-title">${esc(t(label))}</div></div>
              ${switchHtml(id, q[field])}
            </div>`).join('')}
        </div>
        <div class="card">
          <div class="setting-row">
            <div class="setting-info"><div class="setting-title">${esc(t('选择文件夹时'))}</div></div>
            <select id="qfFolderAct" class="select">
              <option value="0" ${!q.openFolders ? 'selected' : ''}>${esc(t('仅定位选中'))}</option>
              <option value="1" ${q.openFolders ? 'selected' : ''}>${esc(t('直接打开'))}</option>
            </select>
          </div>
          <div class="setting-row">
            <div class="setting-info"><div class="setting-title">${esc(t('选择文件时'))}</div></div>
            <select id="qfFileAct" class="select">
              <option value="0" ${!q.openFiles ? 'selected' : ''}>${esc(t('仅定位选中'))}</option>
              <option value="1" ${q.openFiles ? 'selected' : ''}>${esc(t('直接打开'))}</option>
            </select>
          </div>
          <div class="setting-row">
            <div class="setting-info"><div class="setting-title">${esc(t('弹窗位置'))}</div></div>
            <select id="qfPos" class="select">
              <option value="1" ${q.atPointer ? 'selected' : ''}>${esc(t('鼠标位置'))}</option>
              <option value="0" ${!q.atPointer ? 'selected' : ''}>${esc(t('当前列表上方'))}</option>
            </select>
          </div>
          <div class="setting-row">
            <div class="setting-info"><div class="setting-title">${esc(t('可见候选数量'))}</div></div>
            <select id="qfRows" class="select">
              ${[5, 6, 7, 8, 9, 10, 11, 12].map(n => `<option value="${n}" ${q.visibleRows === n ? 'selected' : ''}>${n}</option>`).join('')}
            </select>
          </div>
          <div class="setting-row">
            <div class="setting-info"><div class="setting-title">${esc(t('显示原生图标'))}</div></div>
            ${switchHtml('qfIcons', q.showIcons)}
          </div>
        </div>
        <div class="hint-banner muted">${esc(t('系统文件窗口中的文件始终只选中；菜单命令仅定位，不自动执行。'))}</div>
      </div>`;

    const save = () => runAction(async () => {
      state.settings = await rpc('features.saveQuickFind', {
        boxes: document.getElementById('qfBoxes').checked,
        lists: document.getElementById('qfLists').checked,
        explorer: document.getElementById('qfExplorer').checked,
        dialogs: document.getElementById('qfDialogs').checked,
        openFolders: document.getElementById('qfFolderAct').value === '1',
        openFiles: document.getElementById('qfFileAct').value === '1',
        atPointer: document.getElementById('qfPos').value === '1',
        visibleRows: Number(document.getElementById('qfRows').value),
        showIcons: document.getElementById('qfIcons').checked
      });
      renderSidebar();
    });

    ['qfBoxes', 'qfLists', 'qfExplorer', 'qfDialogs', 'qfIcons', 'qfFolderAct', 'qfFileAct', 'qfPos', 'qfRows']
      .forEach(id => document.getElementById(id).addEventListener('change', save));
  }

  // 7. Tabs Page (Win10 only)
  function renderTabsPage(root) {
    const s = state.settings;
    root.innerHTML = `
      <div class="stack">
        <div class="card">
          <div class="setting-row">
            <div class="setting-info">
              <div class="setting-title">${esc(t('资源管理器多标签（Windows 10）'))}</div>
              <div class="setting-desc">${esc(t('悬停标签：滚轮切换，中键关闭；右键可新建和设置。升级后请重新打开文件夹窗口。'))}</div>
            </div>
            ${switchHtml('tabsMaster', s.tabs)}
          </div>
          <div class="setting-row">
            <div class="setting-info">
              <div class="setting-title">${esc(t('始终在新标签中打开文件夹'))}</div>
              <div class="setting-desc">${esc(t('首个窗口正常打开；桌面或其他软件另开文件夹时优先使用新标签；标签右键仍可开新窗口。'))}</div>
            </div>
            ${switchHtml('tabsPreferNew', s.preferNewTab, !s.tabs)}
          </div>
        </div>
      </div>`;

    const commit = () => runAction(async () => {
      const updated = await rpc('features.setTabs', {
        enabled: document.getElementById('tabsMaster').checked,
        preferNewTab: document.getElementById('tabsPreferNew').checked
      });
      state.settings = updated;
      renderSidebar();
      renderPage();
      if (updated.tabsStatus && updated.tabs && updated.tabsStatus.windows > 0 && updated.tabsStatus.visible === 0) {
        await showAlert(t('ShibaKit 多标签'), t('设置已保存，已打开的文件夹窗口尚未显示标签栏。\n请关闭后重新打开文件夹窗口。标签栏由这里的开关控制，无需在资源管理器菜单中勾选。\n仍未显示时，可复制诊断信息查看加载状态。'));
      }
    });
    document.getElementById('tabsMaster').addEventListener('change', commit);
    document.getElementById('tabsPreferNew').addEventListener('change', commit);
  }

  // 8. Context Menu Manager Page
  function renderContextMenusPage(root) {
    const c = state.ctx;
    root.innerHTML = `
      <div class="ctx-toolbar">
        <div style="display:flex;align-items:center;gap:10px;margin-right:auto;">
          ${switchHtml('ctxEnableSwitch', c.enabled)}
          <span style="font-weight:500;">${esc(t('启用右键菜单管理'))}</span>
        </div>
        <div id="ctxExtWrap" class="${c.scene === 'extension' ? '' : 'hidden'}" style="display:flex;align-items:center;gap:6px;">
          <input id="ctxExtInput" class="input" style="width:104px;" value="${esc(c.extension)}" placeholder=".txt">
          <button id="ctxExtPick" class="btn btn-sm" type="button" title="${esc(t('选择扩展名'))}">…</button>
        </div>
        <input id="ctxSearch" class="input" style="width:180px;" value="${esc(c.search)}" placeholder="${esc(t('搜索菜单'))}">
        <button id="ctxActualOrderBtn" class="btn btn-sm ${c.preview ? 'btn-primary' : ''}" type="button">${esc(t('按实际菜单排序…'))}</button>
        <button id="ctxRefreshBtn" class="btn btn-sm" type="button">${svgIcon('refresh', 14)} ${esc(t('刷新'))}</button>
        <button id="ctxRestoreAllBtn" class="btn btn-sm" type="button">${esc(t('批量还原'))}</button>
      </div>
      <div class="ctx-split">
        <div class="card ctx-scenes">
          ${SCENES.map(sc => `<button class="scene-btn ${c.scene === sc.key ? 'active' : ''}" data-scene="${sc.key}" type="button">${esc(t(sc.label))}</button>`).join('')}
        </div>
        <div class="card ctx-main">
          <div class="ctx-main-head">
            <div class="segmented">
              <button class="seg-btn ${c.tab === 'originals' ? 'active' : ''}" data-tab="originals" type="button">${esc(t('已有菜单项'))}</button>
              <button class="seg-btn ${c.tab === 'commands' ? 'active' : ''}" data-tab="commands" type="button">${esc(t('ShibaKit 自定义命令'))}</button>
            </div>
            <div id="ctxHeadActions" style="display:flex;align-items:center;gap:6px;"></div>
          </div>
          <div id="ctxList" class="ctx-list"></div>
          <div id="ctxInspector" class="ctx-inspector"></div>
        </div>
      </div>`;

    document.getElementById('ctxEnableSwitch').addEventListener('change', e => runAction(async () => {
      const res = await rpc('context.setEnabled', { enabled: e.target.checked });
      c.enabled = res.enabled;
      if (!res.enabled && res.conflicts > 0) {
        toast(t('有 {0} 项未还原，可能已被其他程序修改。', res.conflicts));
      }
      loadContextMenus();
    }));

    root.querySelectorAll('.scene-btn').forEach(btn => {
      btn.addEventListener('click', () => {
        c.scene = btn.dataset.scene;
        c.selectedOriginal = -1;
        c.selectedCommand = -1;
        renderPage();
        loadContextMenus();
      });
    });

    root.querySelectorAll('.seg-btn[data-tab]').forEach(btn => {
      btn.addEventListener('click', () => {
        c.tab = btn.dataset.tab;
        renderContextList();
      });
    });

    const extInput = document.getElementById('ctxExtInput');
    extInput.addEventListener('keydown', e => {
      if (e.key === 'Enter') {
        c.extension = extInput.value.trim() || '.txt';
        loadContextMenus();
      }
    });
    extInput.addEventListener('blur', () => {
      const next = extInput.value.trim();
      if (next && next !== c.extension) {
        c.extension = next;
        loadContextMenus();
      }
    });

    document.getElementById('ctxExtPick').addEventListener('click', () => openExtensionPicker());

    document.getElementById('ctxSearch').addEventListener('input', e => {
      c.search = e.target.value;
      renderContextList();
    });

    document.getElementById('ctxActualOrderBtn').addEventListener('click', () => {
      c.preview = !c.preview;
      renderPage();
      loadContextMenus();
    });

    document.getElementById('ctxRefreshBtn').addEventListener('click', () => loadContextMenus());
    document.getElementById('ctxRestoreAllBtn').addEventListener('click', () => runAction(async () => {
      if (!await showConfirm(t('右键菜单管理'), t('还原 ShibaKit 对已有菜单所做的修改？'))) return;
      const res = await rpc('context.restoreAll');
      if (res.conflicts > 0) toast(t('有 {0} 项未还原，可能已被其他程序修改。', res.conflicts));
      loadContextMenus();
    }));

    renderContextList();
  }

  function loadContextMenus() {
    const c = state.ctx;
    c.loading = true;
    c.stageText = t('正在读取右键菜单…');
    renderContextList();
    rpc('context.load', { scene: c.scene, extension: c.extension, preview: c.preview }).catch(e => {
      c.loading = false;
      toast(e.message, 'error');
      renderContextList();
    });
  }

  function matchesSearch(label, initials, query) {
    if (!query) return true;
    const q = query.toLowerCase();
    return (label && label.toLowerCase().includes(q)) || (initials && initials.toLowerCase().includes(q));
  }

  function canCustomScene(scene) {
    return ['file', 'extension', 'folder', 'folderBackground', 'drive', 'desktop'].includes(scene);
  }

  function renderContextList() {
    const listEl = document.getElementById('ctxList');
    const headActions = document.getElementById('ctxHeadActions');
    const inspector = document.getElementById('ctxInspector');
    if (!listEl) return;

    const c = state.ctx;
    const customAllowed = canCustomScene(c.scene);

    if (c.tab === 'commands') {
      headActions.innerHTML = `<button id="ctxAddCmdBtn" class="btn btn-sm btn-primary" type="button" ${customAllowed ? '' : 'disabled'}>+ ${esc(t('自定义命令'))}</button>`;
      document.getElementById('ctxAddCmdBtn').addEventListener('click', () => openCommandEditor(-1, {
        scene: c.scene,
        extension: c.extension,
        mode: 'program',
        name: '',
        program: '',
        arguments: '',
        directory: '',
        pathFilter: '',
        icon: '',
        includeChildren: false,
        enabled: true
      }));
    } else {
      headActions.innerHTML = '';
    }

    if (c.loading) {
      listEl.innerHTML = `<div class="hint-banner muted" style="margin:8px;">${esc(c.stageText || t('正在读取右键菜单…'))}</div>`;
      inspector.textContent = '';
      return;
    }

    if (c.tab === 'originals') {
      const childrenByParent = new Map();
      c.originals.forEach(row => {
        if (row.isChild) {
          if (!childrenByParent.has(row.parentIndex)) childrenByParent.set(row.parentIndex, []);
          childrenByParent.get(row.parentIndex).push(row);
        }
      });

      const visibleRows = [];
      for (const row of c.originals) {
        if (row.isChild) continue;
        const kids = childrenByParent.get(row.index) || [];
        if (!c.search) {
          visibleRows.push({ row, hasKids: kids.length > 0 });
          if (kids.length > 0 && c.expanded.has(row.index)) {
            kids.forEach(k => visibleRows.push({ row: k, hasKids: false }));
          }
        } else {
          const selfMatch = !row.separator && matchesSearch(row.label, row.initials, c.search);
          const matchingKids = kids.filter(k => !k.separator && matchesSearch(k.label, k.initials, c.search));
          if (selfMatch || matchingKids.length > 0) {
            visibleRows.push({ row, hasKids: kids.length > 0 });
            matchingKids.forEach(k => visibleRows.push({ row: k, hasKids: false }));
          }
        }
      }

      if (!visibleRows.length) {
        listEl.innerHTML = `<div class="hint-banner muted" style="margin:8px;">${esc(t('此位置没有可管理的入口。'))}</div>`;
      } else {
        listEl.innerHTML = visibleRows.map(({ row, hasKids }) => {
          if (row.separator) return '<div class="ctx-separator"></div>';
          const selected = row.index === c.selectedOriginal ? 'selected' : '';
          const childCls = row.isChild ? 'ctx-child' : '';
          const dimmed = row.hidden ? 'dimmed' : '';
          const expanded = c.expanded.has(row.index);
          const statusLabel = row.hidden ? t('已隐藏') : (row.canHide ? t('已显示') : t('只读'));
          return `
            <div class="list-row ${selected} ${childCls} ${dimmed}" data-idx="${row.index}">
              ${hasKids ? `<button class="icon-btn" data-expand="${row.index}" type="button">${svgIcon(expanded ? 'chevronDown' : 'chevronRight', 13)}</button>` : ''}
              ${row.iconUrl ? `<img class="row-icon" src="${esc(row.iconUrl)}" alt="">` : '<span style="width:18px;display:inline-block;"></span>'}
              <div class="row-main">
                <div class="row-title">${esc(row.label)}</div>
                ${row.source ? `<div class="row-sub">${esc(row.source)}</div>` : ''}
              </div>
              <span class="badge ${row.hidden ? 'hidden-badge' : row.managed ? 'managed-badge' : ''}">${esc(statusLabel)}</span>
              <div class="row-actions">
                ${row.canHide ? `<button class="icon-btn" data-eye="${row.index}" type="button" title="${esc(t(row.hidden ? '恢复显示' : '隐藏'))}">${svgIcon(row.hidden ? 'eyeOff' : 'eye', 14)}</button>` : ''}
                ${c.enabled && row.canEdit ? `<button class="icon-btn" data-editapp="${row.index}" type="button" title="${esc(t('名称和图标…'))}">${svgIcon('edit', 14)}</button>` : ''}
              </div>
            </div>`;
        }).join('');

        listEl.querySelectorAll('.list-row[data-idx]').forEach(el => {
          const idx = Number(el.dataset.idx);
          el.addEventListener('click', () => {
            c.selectedOriginal = idx;
            renderContextList();
          });
        });
        listEl.querySelectorAll('[data-expand]').forEach(btn => {
          btn.addEventListener('click', e => {
            e.stopPropagation();
            const idx = Number(btn.dataset.expand);
            if (c.expanded.has(idx)) c.expanded.delete(idx); else c.expanded.add(idx);
            renderContextList();
          });
        });
        listEl.querySelectorAll('[data-eye]').forEach(btn => {
          btn.addEventListener('click', e => {
            e.stopPropagation();
            toggleOriginalVisibility(Number(btn.dataset.eye), true);
          });
        });
        listEl.querySelectorAll('[data-editapp]').forEach(btn => {
          btn.addEventListener('click', e => {
            e.stopPropagation();
            openAppearanceEditor(c.originals[Number(btn.dataset.editapp)]);
          });
        });
      }

      const sel = c.originals.find(r => r.index === c.selectedOriginal);
      if (!sel || sel.separator) {
        inspector.innerHTML = `<span>${esc(t('此类别可查看已有菜单项。'))}</span>`;
      } else {
        const canReg = sel.source && (sel.source.startsWith('HKCU\\') || sel.source.startsWith('HKLM\\'));
        inspector.innerHTML = `
          <div style="min-width:0;flex:1;">
            <div style="color:var(--text);font-weight:500;">${esc(sel.label)}</div>
            <div style="overflow:hidden;text-overflow:ellipsis;white-space:nowrap;">${esc(sel.source || t('此菜单项由资源管理器生成，当前仅可查看。'))}</div>
          </div>
          <div style="display:flex;gap:6px;flex-wrap:wrap;">
            ${sel.canHide ? `<button id="ctxInspectToggle" class="btn btn-sm" type="button">${esc(t(sel.hidden ? '恢复显示' : '隐藏'))}</button>` : ''}
            ${c.enabled && sel.canEdit ? `<button id="ctxInspectApp" class="btn btn-sm" type="button">${esc(t('名称和图标…'))}</button>` : ''}
            ${sel.managed ? `<button id="ctxInspectRestore" class="btn btn-sm" type="button">${esc(t('还原'))}</button>` : ''}
            ${customAllowed && sel.program ? `<button id="ctxInspectCopy" class="btn btn-sm" type="button">${esc(t('加入自定义'))}</button>` : ''}
            ${sel.command ? `<button id="ctxInspectDetail" class="btn btn-sm" type="button">${esc(t('查看详情'))}</button>` : ''}
            ${canReg ? `<button id="ctxInspectReg" class="btn btn-sm" type="button">${esc(t('打开注册表…'))}</button>` : ''}
          </div>`;
        if (sel.canHide) document.getElementById('ctxInspectToggle').addEventListener('click', () => toggleOriginalVisibility(sel.index, false));
        if (c.enabled && sel.canEdit) document.getElementById('ctxInspectApp').addEventListener('click', () => openAppearanceEditor(sel));
        if (sel.managed) document.getElementById('ctxInspectRestore').addEventListener('click', () => runAction(async () => {
          await rpc('context.restoreOriginal', { index: sel.index });
          loadContextMenus();
        }));
        if (customAllowed && sel.program) document.getElementById('ctxInspectCopy').addEventListener('click', () => openCommandEditor(-1, {
          scene: c.scene, extension: c.extension, mode: 'program',
          name: sel.label, program: sel.program, arguments: sel.arguments || '',
          directory: '', pathFilter: '', icon: sel.icon || '', includeChildren: false, enabled: true
        }));
        if (sel.command) document.getElementById('ctxInspectDetail').addEventListener('click', () => {
          showAlert(t('查看详情'), `${sel.label}\n${sel.source}\n\n${sel.command}`);
        });
        if (canReg) document.getElementById('ctxInspectReg').addEventListener('click', () => runAction(() => rpc('context.openRegistry', { source: sel.source })));
      }
      return;
    }

    // Custom commands tab
    const filtered = c.commands.filter(cmd =>
      cmd.scene === c.scene &&
      (c.scene !== 'extension' || cmd.extension.toLowerCase() === c.extension.toLowerCase()) &&
      matchesSearch(cmd.name, cmd.initials, c.search)
    );

    if (!filtered.length) {
      listEl.innerHTML = `<div class="hint-banner muted" style="margin:8px;">${esc(t('自定义命令按列表顺序显示在 ShibaKit 子菜单。'))}</div>`;
    } else {
      listEl.innerHTML = filtered.map((cmd, pos) => `
        <div class="list-row ${cmd.index === c.selectedCommand ? 'selected' : ''} ${cmd.enabled ? '' : 'dimmed'}" data-cidx="${cmd.index}">
          ${cmd.iconUrl ? `<img class="row-icon" src="${esc(cmd.iconUrl)}" alt="">` : '<span style="width:18px;display:inline-block;"></span>'}
          <div class="row-main">
            <div class="row-title">${esc(cmd.name)}</div>
            <div class="row-sub">${esc(cmd.preview)}</div>
          </div>
          <span class="badge ${cmd.enabled ? '' : 'hidden-badge'}">${esc(cmd.enabled ? t('已显示') : t('已隐藏'))}</span>
          <div class="row-actions">
            ${!c.search ? `<button class="icon-btn" data-up="${cmd.index}" type="button" ${pos === 0 ? 'disabled' : ''}>${svgIcon('up', 14)}</button>` : ''}
            ${!c.search ? `<button class="icon-btn" data-down="${cmd.index}" type="button" ${pos === filtered.length - 1 ? 'disabled' : ''}>${svgIcon('down', 14)}</button>` : ''}
            <button class="icon-btn" data-ctoggle="${cmd.index}" type="button" title="${esc(t(cmd.enabled ? '停用' : '启用'))}">${svgIcon(cmd.enabled ? 'eye' : 'eyeOff', 14)}</button>
            <button class="icon-btn" data-cedit="${cmd.index}" type="button" title="${esc(t('编辑…'))}">${svgIcon('edit', 14)}</button>
          </div>
        </div>`).join('');

      listEl.querySelectorAll('.list-row[data-cidx]').forEach(el => {
        const idx = Number(el.dataset.cidx);
        el.addEventListener('click', () => { c.selectedCommand = idx; renderContextList(); });
        el.addEventListener('dblclick', () => openCommandEditor(idx, c.commands.find(x => x.index === idx)));
      });
      listEl.querySelectorAll('[data-up]').forEach(btn => btn.addEventListener('click', e => {
        e.stopPropagation();
        moveCustomCommand(Number(btn.dataset.up), -1);
      }));
      listEl.querySelectorAll('[data-down]').forEach(btn => btn.addEventListener('click', e => {
        e.stopPropagation();
        moveCustomCommand(Number(btn.dataset.down), 1);
      }));
      listEl.querySelectorAll('[data-ctoggle]').forEach(btn => btn.addEventListener('click', e => {
        e.stopPropagation();
        toggleCustomCommand(Number(btn.dataset.ctoggle), true);
      }));
      listEl.querySelectorAll('[data-cedit]').forEach(btn => btn.addEventListener('click', e => {
        e.stopPropagation();
        const idx = Number(btn.dataset.cedit);
        openCommandEditor(idx, c.commands.find(x => x.index === idx));
      }));
    }

    const selCmd = c.commands.find(cmd => cmd.index === c.selectedCommand);
    if (!selCmd) {
      inspector.innerHTML = `<span>${esc(t('自定义命令按列表顺序显示在 ShibaKit 子菜单。'))}</span>`;
    } else {
      inspector.innerHTML = `
        <div style="min-width:0;flex:1;">
          <div style="color:var(--text);font-weight:500;">${esc(selCmd.name)}</div>
          <div style="overflow:hidden;text-overflow:ellipsis;white-space:nowrap;">${esc(selCmd.preview)}</div>
        </div>
        <div style="display:flex;gap:6px;">
          <button id="cmdEditBtn" class="btn btn-sm" type="button">${esc(t('编辑…'))}</button>
          <button id="cmdToggleBtn" class="btn btn-sm" type="button">${esc(t(selCmd.enabled ? '停用' : '启用'))}</button>
          <button id="cmdDelBtn" class="btn btn-sm btn-danger" type="button">${esc(t('删除'))}</button>
        </div>`;
      document.getElementById('cmdEditBtn').addEventListener('click', () => openCommandEditor(selCmd.index, selCmd));
      document.getElementById('cmdToggleBtn').addEventListener('click', () => toggleCustomCommand(selCmd.index, false));
      document.getElementById('cmdDelBtn').addEventListener('click', () => runAction(async () => {
        if (!await showConfirm(t('右键菜单管理'), t('删除这条自定义命令？'))) return;
        const res = await rpc('context.removeCommand', { index: selCmd.index });
        c.commands = res.commands;
        c.selectedCommand = -1;
        renderContextList();
      }));
    }
  }

  async function toggleOriginalVisibility(idx, skipConfirm) {
    const item = state.ctx.originals.find(r => r.index === idx);
    if (!item || !item.canHide) return;
    if (!skipConfirm && !item.hidden) {
      const grouped = item.shellBlock && !item.handlerRegistration;
      const msg = grouped
        ? t('隐藏此扩展提供的所有右键菜单项？')
        : state.ctx.enabled
          ? t('隐藏此菜单项会影响它适用的所有对象。继续？')
          : t('启用右键菜单管理并隐藏此菜单项？');
      if (!await showConfirm(t('右键菜单管理'), msg)) return;
    }
    await runAction(async () => {
      await rpc('context.toggleOriginal', { index: idx, skipConfirm });
      loadContextMenus();
    });
  }

  async function toggleCustomCommand(idx, skipConfirm) {
    const cmd = state.ctx.commands.find(x => x.index === idx);
    if (!cmd) return;
    if (!skipConfirm && cmd.enabled) {
      if (!await showConfirm(t('右键菜单管理'), t('隐藏此菜单项会影响它适用的所有对象。继续？'))) return;
    }
    await runAction(async () => {
      const res = await rpc('context.toggleCommand', { index: idx });
      state.ctx.commands = res.commands;
      renderContextList();
    });
  }

  async function moveCustomCommand(idx, dir) {
    await runAction(async () => {
      const res = await rpc('context.moveCommand', {
        index: idx, direction: dir, scene: state.ctx.scene, extension: state.ctx.extension
      });
      if (res.commands) {
        state.ctx.commands = res.commands;
        renderContextList();
      }
    });
  }

  // 9. Explorer Entries Page
  function renderExplorerEntriesPage(root) {
    const e = state.entries;
    root.innerHTML = `
      <div class="entries-toolbar">
        <div class="segmented">
          ${[
            ['thisPc', '此电脑'],
            ['navigation', '左侧导航栏'],
            ['desktop', '桌面']
          ].map(([key, label]) => `<button class="seg-btn ${e.surface === key ? 'active' : ''}" data-surf="${key}" type="button">${esc(t(label))}</button>`).join('')}
        </div>
        <div style="display:flex;align-items:center;gap:6px;">
          ${e.surface === 'thisPc' ? `<button id="entRemovedBtn" class="btn btn-sm ${e.removedView ? 'btn-primary' : ''}" type="button">${esc(t(e.removedView ? '返回入口列表' : '已移除'))}</button>` : ''}
          <button id="entListMode" class="icon-btn ${!e.iconView ? 'active' : ''}" type="button" title="${esc(t('列表视图'))}">${svgIcon('list', 15)}</button>
          <button id="entIconMode" class="icon-btn ${e.iconView ? 'active' : ''}" type="button" title="${esc(t('图标视图'))}">${svgIcon('grid', 15)}</button>
          <button id="entRefreshBtn" class="btn btn-sm" type="button">${svgIcon('refresh', 14)} ${esc(t('刷新'))}</button>
        </div>
      </div>
      <div id="entriesContainer" class="card entries-list-wrap"></div>
      <div id="entriesInspector" class="card entries-inspector"></div>`;

    root.querySelectorAll('[data-surf]').forEach(btn => {
      btn.addEventListener('click', () => {
        e.surface = btn.dataset.surf;
        if (e.surface !== 'thisPc') e.removedView = false;
        e.selectedUid = '';
        renderPage();
        loadExplorerEntries();
      });
    });

    const removedBtn = document.getElementById('entRemovedBtn');
    if (removedBtn) {
      removedBtn.addEventListener('click', () => {
        e.removedView = !e.removedView;
        e.selectedUid = '';
        renderPage();
        loadExplorerEntries();
      });
    }

    document.getElementById('entListMode').addEventListener('click', () => runAction(async () => {
      await rpc('entries.setViewMode', { iconView: false });
      e.iconView = false;
      renderPage();
      renderExplorerEntriesList();
    }));
    document.getElementById('entIconMode').addEventListener('click', () => runAction(async () => {
      await rpc('entries.setViewMode', { iconView: true });
      e.iconView = true;
      renderPage();
      renderExplorerEntriesList();
    }));
    document.getElementById('entRefreshBtn').addEventListener('click', () => loadExplorerEntries());
    renderExplorerEntriesList();
  }

  async function loadExplorerEntries() {
    try {
      const res = await rpc('entries.list', { surface: state.entries.surface, removedView: state.entries.removedView });
      state.entries.items = res.items || [];
      state.entries.iconView = !!res.iconView;
      if (state.page === 'explorerEntries') {
        document.getElementById('entListMode')?.classList.toggle('active', !state.entries.iconView);
        document.getElementById('entIconMode')?.classList.toggle('active', state.entries.iconView);
        renderExplorerEntriesList();
      }
    } catch (err) {
      toast(err.message, 'error');
    }
  }

  function renderExplorerEntriesList() {
    const container = document.getElementById('entriesContainer');
    const inspector = document.getElementById('entriesInspector');
    if (!container || !inspector) return;

    const e = state.entries;
    const renderItemsBlock = items => {
      if (e.iconView) {
        return `<div class="entries-grid">${items.map(it => `
          <div class="entry-tile ${it.uid === e.selectedUid ? 'selected' : ''} ${it.hidden ? 'dimmed' : ''}" data-uid="${esc(it.uid)}" title="${esc(it.name)}">
            ${it.iconUrl ? `<img src="${esc(it.iconUrl)}" alt="">` : svgIcon('explorerEntries', 28)}
            <div class="entry-tile-name">${esc(it.name)}</div>
          </div>`).join('')}</div>`;
      }
      return items.map(it => `
        <div class="list-row ${it.uid === e.selectedUid ? 'selected' : ''} ${it.hidden ? 'dimmed' : ''}" data-uid="${esc(it.uid)}">
          ${it.iconUrl ? `<img class="row-icon" src="${esc(it.iconUrl)}" alt="">` : svgIcon('explorerEntries', 16)}
          <div class="row-main">
            <div class="row-title">${esc(it.name)}</div>
            ${it.target ? `<div class="row-sub">${esc(it.target)}</div>` : ''}
          </div>
          <span class="badge ${it.hidden ? 'hidden-badge' : ''}">${esc(it.statusText)}</span>
          ${!e.removedView && it.canChange ? `
            <button class="icon-btn" data-enteye="${esc(it.uid)}" type="button" title="${esc(t(it.hidden ? '显示' : '隐藏'))}">${svgIcon(it.hidden ? 'eyeOff' : 'eye', 14)}</button>` : ''}
        </div>`).join('');
    };

    if (!e.items.length) {
      container.innerHTML = `<div class="hint-banner muted">${esc(t('此位置没有可管理的入口。'))}</div>`;
    } else if (e.surface === 'thisPc') {
      const labels = ['文件夹 ({0})', '设备和驱动器 ({0})', '网络位置 ({0})'];
      container.innerHTML = labels.map((tpl, g) => {
        const groupItems = e.items.filter(it => it.group === g);
        const collapsed = e.collapsed[g];
        return `
          <div class="entries-group-head" data-group="${g}">
            ${svgIcon(collapsed ? 'chevronRight' : 'chevronDown', 13)}
            <span>${esc(t(tpl, groupItems.length))}</span>
          </div>
          ${collapsed ? '' : renderItemsBlock(groupItems)}`;
      }).join('');
      container.querySelectorAll('[data-group]').forEach(h => {
        h.addEventListener('click', () => {
          const g = Number(h.dataset.group);
          e.collapsed[g] = !e.collapsed[g];
          renderExplorerEntriesList();
        });
      });
    } else {
      container.innerHTML = renderItemsBlock(e.items);
    }

    container.querySelectorAll('[data-uid]').forEach(el => {
      el.addEventListener('click', () => {
        e.selectedUid = el.dataset.uid;
        renderExplorerEntriesList();
      });
    });
    container.querySelectorAll('[data-enteye]').forEach(btn => {
      btn.addEventListener('click', ev => {
        ev.stopPropagation();
        entryMutate('entries.toggle', btn.dataset.enteye);
      });
    });

    const sel = e.items.find(it => it.uid === e.selectedUid) || null;
    const subLine = sel
      ? `${sel.statusText} · ${sel.sourceText}`
      : t('改动立即保存。如果资源管理器仍显示旧入口，请关闭后重新打开窗口。');
    const detailLine = sel
      ? (sel.target ? t('目标路径：{0}', sel.target) : (sel.shortcut ? t('快捷方式：{0}', sel.shortcut) : (sel.id ? t('系统入口标识：{0}', sel.id) : '')))
      : '';

    inspector.innerHTML = `
      <div class="inspector-left">
        ${sel && sel.iconUrl ? `<img class="inspector-icon" src="${esc(sel.iconUrl)}" alt="">` : svgIcon('explorerEntries', 26)}
        <div style="min-width:0;">
          <div style="font-weight:600;">${esc(sel ? sel.name : t(e.items.length ? '请选择一个入口。' : '此位置没有可管理的入口。'))}</div>
          <div class="row-sub">${esc(subLine)}</div>
          ${detailLine ? `<div class="row-sub">${esc(detailLine)}</div>` : ''}
        </div>
      </div>
      <div style="display:flex;gap:6px;flex-wrap:wrap;">
        ${e.removedView
          ? `<button id="entRecover" class="btn btn-sm btn-primary" type="button" ${sel && sel.canChange ? '' : 'disabled'}>${esc(t('恢复入口'))}</button>`
          : `<button id="entAdd" class="btn btn-sm btn-primary" type="button">${esc(t('添加文件夹…'))}</button>
             <button id="entToggle" class="btn btn-sm" type="button" ${sel && sel.canChange ? '' : 'disabled'}>${esc(t(sel && sel.hidden ? '显示' : '隐藏'))}</button>
             <button id="entRestore" class="btn btn-sm" type="button" ${sel && sel.restorable ? '' : 'disabled'}>${esc(t('还原'))}</button>
             <button id="entRemove" class="btn btn-sm btn-danger" type="button" ${sel && sel.canRemove ? '' : 'disabled'}>${esc(t('移除入口'))}</button>`}
      </div>`;

    if (e.removedView) {
      document.getElementById('entRecover')?.addEventListener('click', () => sel && entryMutate('entries.recover', sel.uid));
    } else {
      document.getElementById('entAdd')?.addEventListener('click', () => runAction(async () => {
        const res = await rpc('entries.addFolder', { surface: e.surface });
        if (!res.cancelled) {
          e.items = res.items || [];
          renderExplorerEntriesList();
        }
      }));
      document.getElementById('entToggle')?.addEventListener('click', () => sel && entryMutate('entries.toggle', sel.uid));
      document.getElementById('entRestore')?.addEventListener('click', () => sel && entryMutate('entries.restore', sel.uid));
      document.getElementById('entRemove')?.addEventListener('click', () => sel && entryMutate('entries.remove', sel.uid));
    }
  }

  function entryMutate(method, uid) {
    runAction(async () => {
      const res = await rpc(method, { uid });
      state.entries.items = res.items || [];
      if (!state.entries.items.some(it => it.uid === state.entries.selectedUid)) {
        state.entries.selectedUid = '';
      }
      renderExplorerEntriesList();
    });
  }

  // 10. Preferences Page
  function renderPreferencesPage(root) {
    const s = state.settings;
    const langChoice = state.language.choice;
    const customName = state.language.customName;

    root.innerHTML = `
      <div class="stack">
        <div class="card">
          <div class="setting-row">
            <div class="setting-info"><div class="setting-title">${esc(t('外观主题'))}</div></div>
            <select id="prefTheme" class="select">
              <option value="system" ${s.theme === 'system' ? 'selected' : ''}>${esc(t('跟随系统'))}</option>
              <option value="light" ${s.theme === 'light' ? 'selected' : ''}>${esc(t('浅色'))}</option>
              <option value="dark" ${s.theme === 'dark' ? 'selected' : ''}>${esc(t('深色'))}</option>
            </select>
          </div>
          <div class="setting-row">
            <div class="setting-info"><div class="setting-title">${esc(t('界面语言'))}</div></div>
            <div style="display:flex;align-items:center;gap:8px;flex-wrap:wrap;">
              <select id="prefLang" class="select">
                <option value="0" ${langChoice === 0 ? 'selected' : ''}>简体中文</option>
                <option value="1" ${langChoice === 1 ? 'selected' : ''}>English</option>
                ${customName ? `<option value="2" ${langChoice === 2 ? 'selected' : ''}>${esc(customName)}</option>` : ''}
              </select>
              <button id="prefExportLang" class="btn btn-sm" type="button">${esc(t('导出语言模板'))}</button>
              <button id="prefImportLang" class="btn btn-sm" type="button">${esc(t('导入语言文件'))}</button>
            </div>
          </div>
        </div>
        <div class="card">
          <div class="setting-row">
            <div class="setting-info">
              <div class="setting-title">${esc(t('自动更新'))}</div>
              <div class="setting-desc">${esc(t('开启后，打开设置时每天最多检查一次。通用版会自动安装无需管理员授权的更新。'))}</div>
              ${state.update.status ? `<div class="setting-desc" style="color:var(--accent);">${esc(state.update.status)}</div>` : ''}
            </div>
            <div style="display:flex;align-items:center;gap:12px;">
              <button id="prefCheckUpdate" class="btn btn-sm" type="button" ${state.update.busy ? 'disabled' : ''}>${esc(t('检查更新'))}</button>
              ${switchHtml('prefAutoUpdate', s.automaticUpdate, !s.updateConfigured)}
            </div>
          </div>
        </div>
        <div class="card">
          <div class="setting-row">
            <div class="setting-info">
              <div class="setting-title">${esc(t('故障排查'))}</div>
              <div class="setting-desc">${esc(t('遇到问题时可复制诊断信息发给开发者排查。'))}</div>
            </div>
            <button id="prefCopyDiag" class="btn btn-sm" type="button">${esc(t('复制诊断信息'))}</button>
          </div>
        </div>
      </div>`;

    document.getElementById('prefTheme').addEventListener('change', e => runAction(async () => {
      const res = await rpc('prefs.setTheme', { mode: e.target.value });
      state.settings = res.settings;
      applyTheme(res.theme);
    }));
    document.getElementById('prefLang').addEventListener('change', e => runAction(async () => {
      const res = await rpc('prefs.setLanguage', { choice: Number(e.target.value) });
      state.language = res.language;
      renderSidebar();
      renderPage();
    }));
    document.getElementById('prefExportLang').addEventListener('click', () => runAction(() => rpc('prefs.exportLanguage')));
    document.getElementById('prefImportLang').addEventListener('click', () => runAction(async () => {
      const res = await rpc('prefs.importLanguage');
      if (!res.cancelled && res.language) {
        state.language = res.language;
        renderSidebar();
        renderPage();
      }
    }));
    document.getElementById('prefAutoUpdate').addEventListener('change', e => runAction(async () => {
      state.settings = await rpc('prefs.setAutoUpdate', { enabled: e.target.checked });
    }));
    document.getElementById('prefCheckUpdate').addEventListener('click', () => runAction(() => rpc('update.check')));
    document.getElementById('prefCopyDiag').addEventListener('click', () => runAction(async () => {
      await rpc('prefs.copyDiagnostics');
      toast(t('诊断信息已复制，可粘贴给开发者排查。'));
    }));
  }

  // Modals
  function openModal({ title, bodyHtml, buttons }) {
    return new Promise(resolve => {
      const backdrop = document.getElementById('modalBackdrop');
      document.getElementById('modalTitle').textContent = title;
      const body = document.getElementById('modalBody');
      const footer = document.getElementById('modalFooter');
      body.innerHTML = bodyHtml;
      footer.innerHTML = '';

      const close = val => {
        backdrop.classList.add('hidden');
        document.removeEventListener('keydown', onKey);
        resolve(val);
      };
      const onKey = e => { if (e.key === 'Escape') close(null); };
      document.addEventListener('keydown', onKey);
      document.getElementById('modalCloseBtn').onclick = () => close(null);

      buttons.forEach(b => {
        const btn = document.createElement('button');
        btn.type = 'button';
        btn.className = `btn ${b.primary ? 'btn-primary' : ''} ${b.danger ? 'btn-danger' : ''}`;
        btn.textContent = b.label;
        btn.onclick = () => {
          if (b.onClick) b.onClick(close, body);
          else close(b.value);
        };
        footer.appendChild(btn);
      });
      backdrop.classList.remove('hidden');
    });
  }

  async function showAlert(title, message) {
    await openModal({
      title,
      bodyHtml: `<div style="white-space:pre-line;">${esc(message)}</div>`,
      buttons: [{ label: t('确定'), primary: true, value: true }]
    });
  }

  async function showConfirm(title, message) {
    const res = await openModal({
      title,
      bodyHtml: `<div style="white-space:pre-line;">${esc(message)}</div>`,
      buttons: [
        { label: t('取消'), value: false },
        { label: t('确定'), primary: true, value: true }
      ]
    });
    return res === true;
  }

  async function showUpdatePrompt(release) {
    const res = await openModal({
      title: t('ShibaKit 更新'),
      bodyHtml: `
        <div style="font-weight:600;">${esc(t('发现新版本 ShibaKit {0}（当前版本 {1}）', release.version, state.version))}</div>
        <div class="form-label">${esc(t('更新内容：'))}</div>
        <div class="release-notes">${esc(release.notes)}</div>
        <div>${esc(t('现在从 GitHub 下载并启动安装吗？'))}</div>`,
      buttons: [
        { label: t('暂不更新'), value: false },
        { label: t('立即更新'), primary: true, value: true }
      ]
    });
    if (res === true) {
      runAction(() => rpc('update.install'));
    }
  }

  async function openAppearanceEditor(item) {
    if (!item) return;
    await openModal({
      title: t('修改名称和图标'),
      bodyHtml: `
        <div class="form-field">
          <label class="form-label">${esc(t('菜单名称'))}</label>
          <input id="appEditName" class="input" value="${esc(item.label)}">
        </div>
        <div class="form-field">
          <label class="form-label">${esc(t('图标位置'))}</label>
          <div class="form-row">
            <input id="appEditIcon" class="input" value="${esc(item.icon || '')}">
            <button id="appPickIcon" class="btn btn-sm" type="button">${esc(t('选择图标'))}</button>
          </div>
        </div>
        <div class="hint-banner muted">${esc(t('留空可还原对应项目的原始名称或图标。'))}</div>`,
      buttons: [
        { label: t('取消'), value: false },
        {
          label: t('保存'), primary: true,
          onClick: close => runAction(async () => {
            await rpc('context.editAppearance', {
              index: item.index,
              name: document.getElementById('appEditName').value,
              icon: document.getElementById('appEditIcon').value
            });
            close(true);
            loadContextMenus();
          })
        }
      ]
    });
  }

  // Wire icon picker inside openAppearanceEditor after DOM creation
  document.addEventListener('click', e => {
    if (e.target && e.target.id === 'appPickIcon') {
      runAction(async () => {
        const res = await rpc('context.pickFile', { kind: 'icon', current: document.getElementById('appEditIcon').value });
        if (!res.cancelled && res.path) document.getElementById('appEditIcon').value = res.path;
      });
    }
  });

  async function openCommandEditor(editIndex, initial) {
    const cmd = Object.assign({}, initial);
    const bodyHtml = `
      <div class="form-field">
        <label class="form-label">${esc(t('菜单名称'))}</label>
        <input id="ceName" class="input" value="${esc(cmd.name)}">
      </div>
      <div class="form-field">
        <label class="form-label">${esc(t('执行方式'))}</label>
        <select id="ceMode" class="select">
          <option value="program" ${cmd.mode === 'program' ? 'selected' : ''}>${esc(t('程序'))}</option>
          <option value="cmd" ${cmd.mode === 'cmd' ? 'selected' : ''}>CMD</option>
          <option value="powershell" ${cmd.mode === 'powershell' ? 'selected' : ''}>PowerShell</option>
          <option value="url" ${cmd.mode === 'url' ? 'selected' : ''}>${esc(t('网址'))}</option>
        </select>
      </div>
      <div class="form-field">
        <label id="ceProgLabel" class="form-label">${esc(t(cmd.mode === 'url' ? '网址' : '程序路径'))}</label>
        <div class="form-row">
          <input id="ceProg" class="input" value="${esc(cmd.program || '')}">
          <button id="ceBrowseProg" class="btn btn-sm" type="button">…</button>
        </div>
      </div>
      <div class="form-field">
        <label id="ceArgsLabel" class="form-label">${esc(t(cmd.mode === 'program' ? '参数' : '命令'))}</label>
        <input id="ceArgs" class="input" value="${esc(cmd.arguments || '')}">
      </div>
      <div class="form-field">
        <label class="form-label">${esc(t('工作目录'))}</label>
        <div class="form-row">
          <input id="ceDir" class="input" value="${esc(cmd.directory || '')}">
          <button id="ceBrowseDir" class="btn btn-sm" type="button">…</button>
        </div>
      </div>
      <div class="form-field">
        <label class="form-label">${esc(t('仅在此文件夹内显示'))}</label>
        <div class="form-row">
          <input id="ceFilter" class="input" value="${esc(cmd.pathFilter || '')}">
          <button id="ceBrowseFilter" class="btn btn-sm" type="button">…</button>
        </div>
      </div>
      <div class="setting-row" style="margin-top:0;padding-top:0;border:0;">
        <span class="setting-title">${esc(t('包括子文件夹'))}</span>
        ${switchHtml('ceChildren', !!cmd.includeChildren)}
      </div>
      <div class="form-field">
        <label class="form-label">${esc(t('图标位置'))}</label>
        <div class="form-row">
          <input id="ceIcon" class="input" value="${esc(cmd.icon || '')}">
          <button id="ceBrowseIcon" class="btn btn-sm" type="button">${esc(t('选择图标'))}</button>
        </div>
      </div>
      <div class="form-field">
        <label class="form-label">${esc(t('执行预览 · 可用 {path} 和 {parent}'))}</label>
        <input id="cePreview" class="input" readonly>
      </div>`;

    const promise = openModal({
      title: t('编辑自定义命令'),
      bodyHtml,
      buttons: [
        { label: t('取消'), value: false },
        {
          label: t('保存'), primary: true,
          onClick: close => runAction(async () => {
            const payload = collectPayload();
            const res = await rpc('context.saveCommand', { index: editIndex, command: payload });
            state.ctx.commands = res.commands;
            state.ctx.tab = 'commands';
            close(true);
            renderContextMenusPage(document.getElementById('pageContent'));
          })
        }
      ]
    });

    function collectPayload() {
      return {
        scene: cmd.scene,
        extension: cmd.extension,
        enabled: cmd.enabled !== false,
        name: document.getElementById('ceName').value,
        mode: document.getElementById('ceMode').value,
        program: document.getElementById('ceProg').value,
        arguments: document.getElementById('ceArgs').value,
        directory: document.getElementById('ceDir').value,
        pathFilter: document.getElementById('ceFilter').value,
        includeChildren: document.getElementById('ceChildren').checked,
        icon: document.getElementById('ceIcon').value
      };
    }

    async function refreshPreview() {
      const m = document.getElementById('ceMode').value;
      const isProg = m === 'program', isUrl = m === 'url';
      document.getElementById('ceProgLabel').textContent = t(isUrl ? '网址' : '程序路径');
      document.getElementById('ceArgsLabel').textContent = t(isProg ? '参数' : '命令');
      document.getElementById('ceProg').disabled = !(isProg || isUrl);
      document.getElementById('ceBrowseProg').disabled = !isProg;
      document.getElementById('ceArgs').disabled = isUrl;
      document.getElementById('ceDir').disabled = isUrl;
      document.getElementById('ceBrowseDir').disabled = isUrl;
      try {
        const res = await rpc('context.previewCommand', collectPayload());
        document.getElementById('cePreview').value = res.preview || '';
      } catch {
        document.getElementById('cePreview').value = '';
      }
    }

    ['ceName', 'ceMode', 'ceProg', 'ceArgs', 'ceDir', 'ceFilter', 'ceIcon'].forEach(id => {
      document.getElementById(id).addEventListener('input', refreshPreview);
      document.getElementById(id).addEventListener('change', refreshPreview);
    });
    document.getElementById('ceBrowseProg').addEventListener('click', () => runAction(async () => {
      const r = await rpc('context.pickFile', { kind: 'program', current: document.getElementById('ceProg').value });
      if (!r.cancelled && r.path) { document.getElementById('ceProg').value = r.path; refreshPreview(); }
    }));
    document.getElementById('ceBrowseDir').addEventListener('click', () => runAction(async () => {
      const r = await rpc('context.pickFile', { kind: 'folder', current: document.getElementById('ceDir').value });
      if (!r.cancelled && r.path) { document.getElementById('ceDir').value = r.path; refreshPreview(); }
    }));
    document.getElementById('ceBrowseFilter').addEventListener('click', () => runAction(async () => {
      const r = await rpc('context.pickFile', { kind: 'folder', current: document.getElementById('ceFilter').value });
      if (!r.cancelled && r.path) { document.getElementById('ceFilter').value = r.path; refreshPreview(); }
    }));
    document.getElementById('ceBrowseIcon').addEventListener('click', () => runAction(async () => {
      const r = await rpc('context.pickFile', { kind: 'icon', current: document.getElementById('ceIcon').value });
      if (!r.cancelled && r.path) { document.getElementById('ceIcon').value = r.path; refreshPreview(); }
    }));
    refreshPreview();
    await promise;
  }

  async function openExtensionPicker() {
    if (!state.ctx.extensionsCache) {
      state.ctx.extensionsCache = await rpc('context.extensions');
    }
    const map = state.ctx.extensionsCache;
    let activeLetter = 'ALL';
    const letters = Object.keys(map).filter(k => (map[k] || []).length > 0);

    const promise = openModal({
      title: t('选择扩展名'),
      bodyHtml: `
        <div id="extLetters" class="ext-letters">
          <button class="btn btn-sm btn-primary" data-let="ALL" type="button">${esc(t('全部'))}</button>
          ${letters.map(l => `<button class="btn btn-sm" data-let="${l}" type="button">${l}</button>`).join('')}
        </div>
        <div id="extGrid" class="ext-grid"></div>`,
      buttons: [{ label: t('取消'), value: null }]
    });

    function renderGrid() {
      const grid = document.getElementById('extGrid');
      const items = activeLetter === 'ALL'
        ? letters.flatMap(l => map[l])
        : (map[activeLetter] || []);
      grid.innerHTML = items.map(ext => `<button class="btn btn-sm" data-ext="${esc(ext)}" type="button">${esc(ext)}</button>`).join('');
      grid.querySelectorAll('[data-ext]').forEach(b => {
        b.addEventListener('click', () => {
          state.ctx.extension = b.dataset.ext;
          const input = document.getElementById('ctxExtInput');
          if (input) input.value = b.dataset.ext;
          document.getElementById('modalCloseBtn').click();
          loadContextMenus();
        });
      });
    }

    document.getElementById('extLetters').querySelectorAll('[data-let]').forEach(btn => {
      btn.addEventListener('click', () => {
        activeLetter = btn.dataset.let;
        document.getElementById('extLetters').querySelectorAll('[data-let]').forEach(b => b.classList.toggle('btn-primary', b === btn));
        renderGrid();
      });
    });
    renderGrid();
    await promise;
  }

  // Sidebar Resizing
  function setupSplitter() {
    const splitter = document.getElementById('sidebarSplitter');
    let dragging = false;
    splitter.addEventListener('mousedown', () => { dragging = true; });
    window.addEventListener('mousemove', e => {
      if (!dragging) return;
      const width = Math.max(196, Math.min(272, e.clientX));
      document.documentElement.style.setProperty('--sidebar-width', `${width}px`);
    });
    window.addEventListener('mouseup', () => { dragging = false; });
  }

  // Message Listener
  if (window.chrome && window.chrome.webview) {
    window.chrome.webview.addEventListener('message', ev => {
      const msg = ev.data;
      if (!msg || typeof msg !== 'object') return;
      if (msg.type === 'response') {
        const entry = pendingRpc.get(msg.id);
        if (!entry) return;
        pendingRpc.delete(msg.id);
        if (msg.ok) entry.resolve(msg.result);
        else entry.reject(new Error(msg.error || 'Operation failed'));
      } else if (msg.type === 'event') {
        handleEvent(msg.event, msg.payload);
      }
    });
  }

  function handleEvent(event, payload) {
    if (event === 'navigate' && payload && payload.page) {
      navigate(payload.page);
    } else if (event === 'theme.changed' && payload) {
      applyTheme(payload);
    } else if (event === 'ui.toast' && payload) {
      toast(payload.message, payload.kind || 'info');
    } else if (event === 'context.progress' && payload) {
      if (payload.stage === 'readingShell') {
        state.ctx.stageText = t('正在读取资源管理器中的实际菜单…');
        if (state.page === 'contextMenus') renderContextList();
      }
    } else if (event === 'context.loaded' && payload) {
      state.ctx.loading = false;
      if (payload.error) {
        toast(payload.error, 'error');
      } else {
        state.ctx.enabled = !!payload.enabled;
        state.ctx.originals = payload.originals || [];
        state.ctx.commands = payload.commands || [];
        if (state.page === 'contextMenus') {
          const sw = document.getElementById('ctxEnableSwitch');
          if (sw) sw.checked = state.ctx.enabled;
          renderContextList();
        }
      }
    } else if (event === 'update.state' && payload) {
      state.update = payload;
      renderUpdateTrigger();
      if (state.page === 'preferences') renderPage();
      if (payload.state === 'availablePrompt' && payload.available) {
        showUpdatePrompt(payload.available);
      } else if (payload.state === 'upToDate') {
        showAlert(t('ShibaKit 更新'), t('当前已是最新版本。'));
      } else if (payload.state === 'error' && payload.status) {
        toast(payload.status, 'error');
      }
    }
  }

  async function init() {
    setupSplitter();
    document.getElementById('updateTrigger').addEventListener('click', () => {
      if (state.update.available && !state.update.busy) {
        showUpdatePrompt(state.update.available);
      } else {
        runAction(() => rpc('update.check'));
      }
    });

    const data = await rpc('app.bootstrap');
    state.version = data.version;
    state.arch = data.arch || 'x64';
    state.language = data.language;
    state.settings = data.settings;
    state.update = data.update || state.update;
    applyTheme(data.theme);
    navigate(data.initialPage || 'features');
    window.chrome.webview.postMessage({ type: 'ui.ready' });
  }

  init().catch(err => {
    toast(err && err.message ? err.message : 'Initialization failed', 'error');
    if (window.chrome && window.chrome.webview) {
      window.chrome.webview.postMessage({ type: 'ui.ready' });
    }
  });
})();
