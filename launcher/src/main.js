import './theme.css';
import './layout.css';
import './components.css';
import { listen } from '@tauri-apps/api/event';
import { api, esc, icon, refreshIcons, errText, toast } from './util.js';
import { t, initLang, getLang } from './i18n.js';
import * as play from './pages/play.js';
import { applyHero } from './pages/play.js';
import * as settings from './pages/settings.js';
import * as setup from './pages/setup.js';
import * as about from './pages/about.js';
import * as mods from './pages/mods.js';
import { upd, notify, checkNow, available } from './update.js';
import { initMenu, setKeys, setHelp, confirmBox, focusStart, resetViewFocus } from './menu.js';

/*
 * The screens, as tabs along the top (the Eshmel Weave look): Home, What's New, Mods, Game settings, Settings. Setup has no tab
 * of its own: Home's Set up button and the Mods page's Build now open it, and Home's tab stays lit while it is open.
 * Game settings and Settings are the one Settings page (pages/settings.js) showing the game's sections or the launcher's own.
 * Back (Esc, B) returns to Home.
 */
const TITLE = 'play';
const PAGES = {
  play: { mod: play, key: 'nav.home', help: 'nav.playHelp', icon: 'play' },
  about: { mod: about, key: 'nav.news', help: 'nav.aboutHelp', icon: 'info' },
  mods: { mod: mods, key: 'nav.mods', help: 'nav.modsHelp', icon: 'package' },
  settings: { mod: settings, key: 'nav.gameSettings', help: 'nav.settingsHelp', icon: 'settings', opts: { scope: 'game' } },
  launcher: { mod: settings, key: 'nav.launcherSettings', help: 'nav.launcherHelp', icon: 'wrench', opts: { scope: 'launcher' } },
  setup: { mod: setup, key: 'nav.setup', help: 'nav.setupHelp', icon: 'hammer', hidden: true, tabOf: 'play' },
};

const nav = document.getElementById('nav');
const view = document.getElementById('view');
let current = null;
let statusHandler = null;
let setupHandler = null;
let logHandler = null;
let pageKeys = [];                                     // key help of the open page
let leaveGuard = null;                                 // asked before a panel screen is left

const ctx = {
  go,
  onStatus(fn) { statusHandler = fn; },
  onSetup(fn) { setupHandler = fn; },
  onLog(fn) { logHandler = fn; },
  /** Repaints the surrounding chrome only: window title, nav labels, language attribute. The open page keeps its state. */
  shell() { drawShell(); },
  /** Renders the open page again from disk (after a save). */
  reload() { if (current) go(current); },
  /** Repaints the chrome and renders the open page again from disk. */
  redraw() { redrawForLang(); },
  /** Key help of the open page (see setKeys in menu.js); "Back" is added on a panel screen. */
  keys(list) {
    pageKeys = list || [];
    drawKeys();
  },
  /** `fn` resolves to false to keep the screen open when back is pressed (unsaved changes). */
  guard(fn) { leaveGuard = fn; },
  help(text) { setHelp(text); },
  confirm: confirmBox,
};

function drawNav() {
  const lit = current && PAGES[current] && PAGES[current].tabOf ? PAGES[current].tabOf : current;
  const item = (id, p) =>
    `<button class="nav-item ${id === lit ? 'active' : ''}" data-page="${id}" data-help="${esc(t(p.help))}">${icon(p.icon)}<span class="label">${esc(t(p.key))}</span></button>`;
  nav.innerHTML =
    Object.entries(PAGES).filter(([, p]) => !p.hidden).map(([id, p]) => item(id, p)).join('') +
    (available() || upd.status.state === 'done'
      ? `<button class="nav-item update-pill" data-page="about" data-help="${esc(t('nav.aboutHelp'))}">${icon('circle-arrow-up')}<span class="label">${esc(
          upd.status.state === 'done' ? t('nav.restartUpdate') : t('nav.updateTo', { version: upd.check.latest.version }),
        )}</span></button>`
      : '');
  nav.querySelectorAll('[data-page]').forEach((b) => b.addEventListener('click', () => navigate(b.dataset.page)));
  document.getElementById('rail-settings').classList.toggle('active', current === 'launcher');
  refreshIcons();
}

function drawKeys() {
  const onTitle = current === TITLE;
  setKeys([
    ...pageKeys,
    onTitle ? { kbd: 'Enter', pad: 'A', label: t('keys.confirm') } : { kbd: 'Esc', pad: 'B', label: t('keys.back'), run: back },
  ]);
}

/** A tab or the rail: asks the open page first, as back does (unsaved settings). */
async function navigate(page) {
  if (page === current) return;
  if (leaveGuard && !(await leaveGuard())) return;
  go(page);
}

/** Esc, Backspace or B: a panel screen goes back to the title. */
async function back() {
  if (current === TITLE) return;
  if (leaveGuard && !(await leaveGuard())) return;
  go(TITLE);
}

/** Repaints the chrome. Translations come from a language pack, so they are escaped like any other text. */
function drawShell() {
  document.title = t('window.title');
  nav.setAttribute('aria-label', t('nav.main'));
  document.getElementById('screen-title').textContent = current === TITLE || !current ? t('brand.title') : t(PAGES[current].key);
  document.getElementById('rail-label').textContent = t('brand.title');
  document.getElementById('rail-folder').title = t('play.openRunFolder');
  document.getElementById('rail-settings').title = t('nav.launcherSettings');
  drawNav();
  drawKeys();
}

/** Redraws the shell and the open page after the interface language changed. */
function redrawForLang() {
  drawShell();
  if (current) go(current);
}

async function go(page, opts = {}) {
  current = page;
  statusHandler = null;
  setupHandler = null;
  logHandler = null;
  pageKeys = [];
  leaveGuard = null;
  resetViewFocus();
  document.body.dataset.screen = page === TITLE ? 'title' : 'panel';
  document.getElementById('hero-bg').hidden = page !== TITLE;
  setHelp('');
  drawShell();
  view.scrollTop = 0;
  try {
    await PAGES[page].mod.render(view, { ...ctx, ...(PAGES[page].opts || {}), ...opts, page });
  } catch (e) {
    view.innerHTML = `<div class="page"><div class="banner danger">${icon('circle-x')}<div>${errText(e)}</div></div></div>`;
    toast(errText(e), 'error');
  }
  refreshIcons();
  focusStart('view');
}

async function boot() {
  initMenu({ back });
  applyHero();
  document.getElementById('rail-home').addEventListener('click', () => navigate(TITLE));
  document.getElementById('rail-settings').addEventListener('click', () => navigate('launcher'));
  document.getElementById('rail-folder').addEventListener('click', () => api('open_game_dir').catch((e) => toast(errText(e), 'error')));
  await listen('game-status', (ev) => statusHandler && statusHandler(ev.payload));
  await listen('setup-status', (ev) => setupHandler && setupHandler(ev.payload));
  await listen('setup-log', (ev) => logHandler && logHandler(ev.payload));
  await listen('update-status', (ev) => {
    upd.status = ev.payload;
    notify();
  });
  upd.listeners.add(drawNav);
  let cfg = { dump_dir: '' };
  try {
    cfg = await api('get_config');
  } catch (e) {
    toast(errText(e), 'error');
  }
  await initLang(() => redrawForLang(), cfg.lang);
  drawShell();
  // first run: no game files chosen yet
  go(cfg.dump_dir ? 'play' : 'setup', { firstRun: !cfg.dump_dir });
  // The game's own menu art (gameart.js, Settings > "Use the game's assets") dressed the earlier look; the Eshmel Weave look has its
  // own picture slot on Home instead, so it is not read here and the option is not shown.
  if (!cfg.skip_update_check) checkNow(); // quietly: a failure only shows on the About page
}

boot();

export { redrawForLang, getLang };
