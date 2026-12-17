import { api, esc, icon, refreshIcons, toast, errText } from '../util.js';
import { makeBugReport } from '../bugreport.js';
import { t } from '../i18n.js';
import { statusText, stepTitle } from '../rusttext.js';
import { nativeGame } from '../host.js';
import { countOn } from '../experimental.js';
import { getVersion } from '@tauri-apps/api/app';
import { upd, available } from '../update.js';

/*
 * Home (the Eshmel Weave look): the player's picture behind the page, the launcher's name, the big Play button (Set up while the
 * game is not ready, which opens Setup), the folder buttons, what is missing, the game files, and three cards: the version
 * installed, the mods switched on, and What's New. The install and saves cards follow below the picture.
 *
 * The picture is the player's own: picked here with the picture button, scaled down to the screen and kept in the webview's local
 * storage under HERO_KEY (nothing is written next to the game, and the launcher ships no picture of its own).
 */
const HERO_KEY = 'eshmelweave.hero';
const HERO_MAX = 1920;

/** Shows the saved picture behind Home, or the drawn gradient of theme.css when there is none. */
export function applyHero() {
  const bg = document.getElementById('hero-bg');
  if (!bg) return;
  let url = null;
  try {
    url = localStorage.getItem(HERO_KEY);
  } catch {
    url = null;
  }
  bg.style.setProperty('--hero-image', url ? `url("${url}")` : 'none');
}

/** A picked picture file as a JPEG data URL at most HERO_MAX on its long side (a phone photo would not fit in local storage as it is). */
// Read as a data: URL first: the launcher's content policy allows data: pictures, not blob: ones (tauri.conf.json img-src).
function readAsData(file) {
  return new Promise((resolve, reject) => {
    const r = new FileReader();
    r.onload = () => resolve(String(r.result));
    r.onerror = () => reject(new Error(t('home.pictureBad')));
    r.readAsDataURL(file);
  });
}

async function shrink(file) {
  const src = await readAsData(file);
  return new Promise((resolve, reject) => {
    const img = new Image();
    img.onload = () => {
      if (!img.naturalWidth || !img.naturalHeight) return reject(new Error(t('home.pictureBad')));
      // at most HERO_MAX on the long side, so a tall photo stays small too
      const k = Math.min(1, HERO_MAX / Math.max(img.naturalWidth, img.naturalHeight));
      const c = document.createElement('canvas');
      c.width = Math.max(1, Math.round(img.naturalWidth * k));
      c.height = Math.max(1, Math.round(img.naturalHeight * k));
      c.getContext('2d').drawImage(img, 0, 0, c.width, c.height);
      resolve(c.toDataURL('image/jpeg', 0.86));
    };
    img.onerror = () => reject(new Error(t('home.pictureBad')));
    img.src = src;
  });
}

const hex = (c) => '0x' + (c >>> 0).toString(16).toUpperCase().padStart(8, '0');

function statusChip(s) {
  if (s.state === 'building') return `<span class="chip warn">${icon('loader-circle', 'spin')}${esc(t('play.building'))}</span>`;
  if (s.state === 'running') return `<span class="chip warn">${icon('loader-circle', 'spin')}${esc(t('play.running'))}</span>`;
  if (s.state === 'exited') {
    const code = s.code === null || s.code === undefined ? t('play.noExitCode') : t('play.codeWithHex', { code: s.code, hex: hex(s.code) });
    return s.crashed
      ? `<span class="chip danger">${icon('circle-alert')}${esc(t('play.crashed', { code }))}</span>`
      : `<span class="chip ok">${icon('circle-check')}${esc(t('play.exited', { code }))}</span>`;
  }
  return `<span class="chip">${esc(t('play.ready'))}</span>`;
}

/* The line a run ends with comes from play.rs in English; rusttext.js translates it. */
const statusMsg = (s) => statusText(s);

/* The pipeline build before play (pipelines.rs, S1): its progress and the Skip button. */
function buildHtml(s, native) {
  if (s.state !== 'building') return '';
  const pct = s.total ? Math.min(100, Math.round((100 * s.done) / s.total)) : 0;
  return `
    <div class="card">
      <h2>${icon('loader-circle', 'spin')}${esc(t('play.buildTitle'))}<span class="grow"></span><button class="btn" id="skip-build">${esc(t('play.buildSkip'))}</button></h2>
      <p class="dim">${esc(statusMsg(s))}</p>
      <progress max="100" ${s.total ? `value="${pct}"` : ''}></progress>
      <p class="faint">${esc(t(native ? 'play.buildNativeHint' : 'play.buildHint'))}</p>
    </div>`;
}

function reportHtml(s) {
  if (s.state !== 'exited') return '';
  const files = s.files.filter((f) => s.crashed || f.name === 'EshmelWeave.log');
  return `
    <div class="card">
      <h2>${icon(s.crashed ? 'circle-alert' : 'file-text')}${esc(t(s.crashed ? 'play.reportCrashed' : 'play.reportClean'))}</h2>
      <p class="dim">${esc(statusMsg(s))}</p>
      ${files.length ? `<div class="row wrap" style="margin-top: var(--space-4)">${files
        .map((f) => `<button class="btn" data-open="${esc(f.name)}">${icon('file-text')}${esc(f.name)}${f.fresh && f.name !== 'EshmelWeave.log' ? esc(t('play.fileNew')) : ''}</button>`)
        .join('')}</div>` : ''}
      ${s.crashed ? `<div class="row" style="margin-top: var(--space-4)"><button class="btn" id="bug-report" data-help="${esc(t('about.report.text'))}">${icon('archive')}${esc(t('about.report.make'))}</button></div>` : ''}
    </div>`;
}

const when = (secs) => (secs ? new Date(secs * 1000).toLocaleString() : '');
const mb = (b) => (b >= 1024 ** 2 ? `${(b / 1024 ** 2).toFixed(1)} MB` : `${Math.max(1, Math.round(b / 1024))} KB`);

/* Saves (saves.rs): the save folder, its backups in save-backups/, and Back up now, Restore, Import. */
function savesHtml(sv, running, busy) {
  if (!sv) return '';
  const dis = running || busy ? 'disabled' : '';
  const last = sv.backups[0];
  const opts = sv.backups
    .map((b) => `<option value="${esc(b.name)}">${esc(when(b.made_at))} · ${esc(t(`play.saves.reason.${b.reason}`))} · ${esc(t('play.saves.files', { count: b.files, size: mb(b.bytes) }))}</option>`)
    .join('');
  return `
    <div class="card">
      <h2>${icon('archive')}${esc(t('play.saves.title'))}</h2>
      <dl class="kv">
        <dt>${esc(t('play.saves.folder'))}</dt>
        <dd>${sv.root ? `<div class="path">${esc(sv.root)}</div>${sv.root_exists ? '' : `<span class="faint">${esc(t('play.saves.none'))}</span>`}` : `<span class="faint">${esc(t('play.saves.unknown'))}</span>`}</dd>
        <dt>${esc(t('play.saves.last'))}</dt>
        <dd>${last ? esc(`${when(last.made_at)} · ${t(`play.saves.reason.${last.reason}`)}`) : `<span class="faint">${esc(t('play.saves.noBackups'))}</span>`}</dd>
      </dl>
      <div class="row wrap">
        <button class="btn" id="saves-backup" data-help="${esc(t('play.saves.backupHint'))}" ${dis || !sv.root_exists ? 'disabled' : ''}>${icon('archive')}${esc(t('play.saves.backup'))}</button>
        <button class="btn" id="saves-open" ${sv.backups.length ? '' : 'disabled'}>${icon('folder-open')}${esc(t('play.saves.open'))}</button>
        <button class="btn" id="saves-import" data-help="${esc(t('play.saves.importHint'))}" ${dis || !sv.root ? 'disabled' : ''}>${icon('download')}${esc(t('play.saves.import'))}</button>
      </div>
      ${sv.backups.length ? `<div class="row wrap">
        <select id="saves-pick" aria-label="${esc(t('play.saves.pick'))}" ${dis}>${opts}</select>
        <button class="btn" id="saves-restore" data-help="${esc(t('play.saves.restoreHint'))}" ${dis}>${icon('history')}${esc(t('play.saves.restore'))}</button>
      </div>` : ''}
      ${sv.auto_error ? `<div class="banner warn">${icon('triangle-alert')}<div>${esc(t('play.saves.autoFailed', { error: sv.auto_error }))}</div></div>` : ''}
      ${sv.elsewhere ? `<div class="banner info">${icon('info')}<div>${esc(t('play.saves.elsewhere', { path: sv.elsewhere }))}</div></div>` : ''}
      <p class="faint">${esc(t('play.saves.note'))}</p>
    </div>`;
}

export async function render(el, ctx) {
  const [cfg, ov] = await Promise.all([api('get_config'), api('get_overview')]);
  const native = nativeGame(cfg.runner);
  const setup = ov.repo_ok ? await api('setup_status') : null;
  const report = cfg.dump_dir && ov.repo_ok ? await api('validate_dump', { path: cfg.dump_dir }) : null;
  const chosen = report && report.chosen;
  let status = await api('game_status');
  // Linux: the selected executable as a non-Steam game (steam.rs)
  let steam = await api('steam_status').catch(() => ({ available: false }));
  let addingSteam = false;
  let saves = ov.repo_ok ? await api('saves_info').catch(() => null) : null;
  let savesBusy = false;
  // Experimental features turned on (settings Experimental tab): a chip by the install title says how many.
  const expOn = ov.repo_ok ? await api('read_settings').then((d) => countOn(d.game || {})).catch(() => 0) : 0;
  const version = await getVersion().catch(() => '');
  const modsSnap = ov.repo_ok ? await api('mods_list').catch(() => null) : null;
  const modsOn = modsSnap ? modsSnap.mods.filter((m) => !m.off_by_name && ((m.has_romfs && m.romfs_on) || (m.has_exefs && m.exefs_on))).length : 0;
  let hasPicture = false;
  try {
    hasPicture = !!localStorage.getItem(HERO_KEY);
  } catch {
    hasPicture = false;
  }
  async function savesAct(fn, okText) {
    savesBusy = true;
    draw();
    try {
      const r = await fn();
      if (r !== false) toast(okText(r), 'ok');
    } catch (e) {
      toast(errText(e), 'error');
    }
    saves = await api('saves_info').catch(() => saves);
    savesBusy = false;
    draw();
  }

  function draw() {
    const running = status.state === 'running' || status.state === 'building';
    const problems = [];
    if (!ov.repo_ok) problems.push(t('play.problemRepo'));
    else if (!cfg.dump_dir) problems.push(t('play.problemNoDump'));
    else if (!chosen) problems.push(t('play.problemBadDump', { path: cfg.dump_dir, errors: report.errors.join(' ') }));
    else if (!setup.complete && ov.exe_gone && setup.progress.state !== 'running') problems.push(t('play.exeGone'));
    else if (!setup.complete) problems.push(t(setup.progress.state === 'running' ? 'play.problemSetupRunning' : 'play.problemSetupUnfinished'));
    const ready = problems.length === 0;
    const left = setup ? setup.steps.filter((x) => x.state !== 'done').map((x) => stepTitle(x)) : [];

    // the big button: Play when the game is ready, Set up (opens Setup) while it is not, the state while it runs
    const needsSetup = !ready && ov.repo_ok && !running;
    const bigBtn = running
      ? `<button class="btn play" id="play" disabled>${icon('loader-circle', 'spin')}${esc(t(status.state === 'building' ? 'play.building' : 'play.running'))}</button>`
      : needsSetup
        ? `<button class="btn play" id="to-setup" data-help="${esc(t('nav.setupHelp'))}">${icon(chosen ? 'wrench' : 'folder-open')}${esc(t(chosen ? 'home.setUp' : 'play.chooseFiles'))}</button>`
        : `<button class="btn play" id="play" data-help="${esc(t('nav.playHelp'))}" ${ready ? '' : 'disabled'}>${icon('play')}${esc(t('home.play'))}</button>`;
    const latest = available() ? upd.check.latest : null;
    const statusLine = problems.length ? problems[0] : running ? statusMsg(status) || t('play.running') : t('home.ready');
    el.innerHTML = `
      <div class="page home">
        <section class="home-hero">
          <div class="wordmark">
            <h1>Eshmel <span class="accent">Weave</span></h1>
            <p>${esc(t('home.subtitle'))}</p>
          </div>
          <div class="hero-actions row">
            ${bigBtn}
            <button class="btn square" id="open-dir" title="${esc(t('play.openRunFolder'))}" data-help="${esc(t('play.runFolderContents'))}" ${ov.repo_ok ? '' : 'disabled'}>${icon('folder')}</button>
            <button class="btn square" id="open-mods" title="${esc(t('play.openModsFolder'))}" data-help="${esc(t('play.modsHint'))}" ${ov.repo_ok ? '' : 'disabled'}>${icon('package')}</button>
            <button class="btn square" id="saves-open-top" title="${esc(t('play.saves.open'))}" data-help="${esc(t('play.saves.open'))}" ${saves && saves.backups.length ? '' : 'disabled'}>${icon('archive')}</button>
            <button class="btn square" id="pick-picture" title="${esc(t('home.picture'))}" data-help="${esc(t('home.pictureHint'))}">${icon('image')}</button>
            ${hasPicture ? `<button class="btn square" id="drop-picture" title="${esc(t('home.pictureDrop'))}" data-help="${esc(t('home.pictureDrop'))}">${icon('image-off')}</button>` : ''}
            <input type="file" id="picture-file" accept="image/*" hidden>
          </div>
          <p class="hero-status ${problems.length ? 'bad' : ''}">${esc(statusLine)}${problems.length > 1 ? ` ${esc(problems.slice(1).join(' '))}` : ''}</p>
          ${ov.not_writable ? `<p class="hero-status bad">${esc(t('common.notWritable', { path: ov.game_dir }))}</p>` : ''}
          <p class="hero-files">${esc(t('home.gameFiles'))} ${chosen ? esc(chosen.path) : esc(t('common.notSet'))}</p>
          <div class="vcards row">
            <button class="vcard" id="card-version" data-help="${esc(t('nav.aboutHelp'))}">
              <span class="vtag">${esc(t('home.installed'))}</span>
              <span class="vtitle">${esc(t('brand.title'))} ${esc(version)}</span>
              <span class="vsub">${esc(setup && setup.complete ? t('home.builtOk') : t('common.notBuiltYet'))}</span>
            </button>
            <button class="vcard" id="card-mods" data-help="${esc(t('nav.modsHelp'))}">
              <span class="vtag">${esc(t('nav.mods'))}</span>
              <span class="vtitle">${esc(modsSnap ? t('home.modsOn', { on: modsOn, all: modsSnap.mods.length }) : '–')}</span>
              <span class="vsub">${esc(t('home.modsSub'))}</span>
            </button>
            <button class="vcard" id="card-news" data-help="${esc(t('nav.aboutHelp'))}">
              <span class="vtag ${latest ? 'warn' : ''}">${esc(latest ? t('home.updateTag') : t('nav.news'))}</span>
              <span class="vtitle">${esc(latest ? t('about.updateTo', { version: latest.version }) : t('home.newsTitle'))}</span>
              <span class="vsub">${esc(latest ? t('home.updateSub') : t('home.newsSub'))}</span>
            </button>
          </div>
        </section>

        <div class="home-details">
        ${buildHtml(status, native)}
        ${reportHtml(status)}

        <div class="card">
          <h2>${icon('hard-drive')}${esc(t('play.install'))}${ready || running || status.state === 'exited' ? statusChip(status) : ''}${expOn ? `<button class="chip warn" id="exp-chip" data-help="${esc(t('play.expOnHint'))}">${icon('flask-conical')}${esc(expOn === 1 ? t('play.expOnOne') : t('play.expOn', { count: expOn }))}</button>` : ''}<span class="grow"></span><button class="btn" id="open-setup">${icon('hammer')}${esc(t('play.openSetup'))}</button></h2>
          <dl class="kv">
            <dt>${esc(t('play.gameFiles'))}</dt>
            <dd>${chosen ? `${esc(chosen.kind === 'update' ? t('common.update', { version: chosen.version }) : chosen.kind === 'base' ? t('common.baseGame') : t('common.folder'))}<div class="path">${esc(chosen.path)}</div>` : `<span class="faint">${esc(t('common.notSet'))}</span>`}</dd>
            <dt>${esc(t('play.dlc'))}</dt>
            <dd>${report && report.dlc && report.dlc.length ? `${esc(t(report.dlc.length === 1 ? 'play.dlcFound' : 'play.dlcFoundMany', { count: report.dlc.length }))}<div class="path">${esc(report.dlc_dir)}</div>` : `<span class="faint">${esc(t('play.dlcNone'))}</span>`}</dd>
            <dt>${esc(t('play.setup'))}</dt>
            <dd>${setup && setup.complete ? esc(t('common.complete')) : `<span class="faint">${esc(left.length ? t('common.todo', { list: left.join(', ') }) : t('common.notStarted'))}</span>`}</dd>
            <dt>${esc(native ? 'EshmelWeave' : t('play.exe'))}</dt>
            <dd>${ov.exe_exists ? esc(t('common.built')) : `<span class="faint">${esc(t('common.notBuiltYet'))}</span>`}<div class="path">${esc(ov.exe)}</div></dd>
            <dt>${esc(t('play.runFolder'))}</dt>
            <dd><div class="path">${esc(ov.game_dir)}</div></dd>
          </dl>
          <div class="row wrap">
            <button class="btn" id="build-pipelines" data-help="${esc(t('play.buildPipelinesHint'))}" ${ready && !running ? '' : 'disabled'}>${icon('gauge')}${esc(t('play.buildPipelines'))}</button>
            ${steam.available ? `<button class="btn" id="add-steam" title="${esc(t(native ? 'play.addToSteamNativeHint' : 'play.addToSteamHint'))}" ${(native ? ready : ov.exe_exists) && !addingSteam ? '' : 'disabled'}>${icon(addingSteam ? 'loader-circle' : 'gamepad-2', addingSteam ? 'spin' : '')}${esc(t(steam.added ? 'play.updateSteam' : 'play.addToSteam'))}</button>` : ''}
          </div>
        </div>
        ${savesHtml(saves, running, savesBusy)}
        <p class="faint">${esc(t('play.footer'))}</p>
        </div>
      </div>`;
    refreshIcons();
    el.querySelector('#play')?.addEventListener('click', () => api('play').catch((e) => toast(errText(e), 'error')));
    el.querySelector('#to-setup')?.addEventListener('click', () => ctx.go('setup'));
    el.querySelector('#open-setup')?.addEventListener('click', () => ctx.go('setup'));
    el.querySelector('#card-version')?.addEventListener('click', () => ctx.go('about'));
    el.querySelector('#card-news')?.addEventListener('click', () => ctx.go('about'));
    el.querySelector('#card-mods')?.addEventListener('click', () => ctx.go('mods'));
    el.querySelector('#saves-open-top')?.addEventListener('click', () => api('saves_open_backups').catch((e) => toast(errText(e), 'error')));
    el.querySelector('#pick-picture')?.addEventListener('click', () => el.querySelector('#picture-file')?.click());
    el.querySelector('#picture-file')?.addEventListener('change', async (ev) => {
      const file = ev.target.files && ev.target.files[0];
      if (!file) return;
      try {
        localStorage.setItem(HERO_KEY, await shrink(file));
        hasPicture = true;
        applyHero();
        draw();
      } catch (e) {
        toast(e && e.name === 'QuotaExceededError' ? t('home.pictureTooBig') : errText(e), 'error');
      }
    });
    el.querySelector('#drop-picture')?.addEventListener('click', () => {
      try {
        localStorage.removeItem(HERO_KEY);
      } catch {
        // nothing saved
      }
      hasPicture = false;
      applyHero();
      draw();
    });
    el.querySelector('#exp-chip')?.addEventListener('click', () => ctx.go('settings', { tab: 'experimental' }));
    el.querySelector('#open-dir')?.addEventListener('click', () => api('open_game_dir').catch((e) => toast(errText(e), 'error')));
    el.querySelector('#open-mods')?.addEventListener('click', () => api('open_mods_dir').catch((e) => toast(errText(e), 'error')));
    el.querySelector('#build-pipelines')?.addEventListener('click', () => api('build_pipelines', { force: false }).catch((e) => toast(errText(e), 'error')));
    el.querySelector('#skip-build')?.addEventListener('click', () => api('skip_pipelines').catch((e) => toast(errText(e), 'error')));
    el.querySelector('#add-steam')?.addEventListener('click', async () => {
      addingSteam = true;
      draw();
      try {
        toast(await api('add_to_steam'), 'ok');
      } catch (e) {
        toast(errText(e), 'error');
      }
      steam = await api('steam_status').catch(() => steam);
      addingSteam = false;
      draw();
    });
    el.querySelector('#saves-backup')?.addEventListener('click', () =>
      savesAct(() => api('saves_backup_now'), (b) => t('play.saves.backedUp', { name: b.name })),
    );
    el.querySelector('#saves-open')?.addEventListener('click', () => api('saves_open_backups').catch((e) => toast(errText(e), 'error')));
    el.querySelector('#saves-restore')?.addEventListener('click', async () => {
      const name = el.querySelector('#saves-pick')?.value;
      const b = saves.backups.find((x) => x.name === name);
      if (!b || !(await ctx.confirm(t('play.saves.restoreAsk', { when: when(b.made_at) }), t('play.saves.restore'), t('common.no')))) return;
      savesAct(() => api('saves_restore', { name }), (kept) => (kept ? t('play.saves.restoredKept', { name: kept.name }) : t('play.saves.restored')));
    });
    el.querySelector('#saves-import')?.addEventListener('click', async () => {
      const path = await api('saves_pick_import').catch((e) => (toast(errText(e), 'error'), null));
      if (!path || !(await ctx.confirm(t('play.saves.importAsk', { path }), t('play.saves.import'), t('common.no')))) return;
      savesAct(() => api('saves_import', { path }), (kept) => (kept ? t('play.saves.importedKept', { name: kept.name }) : t('play.saves.imported')));
    });
    el.querySelector('#bug-report')?.addEventListener('click', () => makeBugReport());
    el.querySelectorAll('[data-open]').forEach((b) =>
      b.addEventListener('click', () => api('open_game_file', { name: b.dataset.open }).catch((e) => toast(errText(e), 'error'))),
    );
  }

  ctx.onStatus(async (s) => {
    // a pipeline build that ended without starting the game: say how it went
    if (status.state === 'building' && s.state === 'idle' && s.message) toast(statusMsg(s), 'ok');
    const ended = (status.state === 'running' || status.state === 'building') && s.state !== 'running' && s.state !== 'building';
    status = s;
    if (ended) saves = await api('saves_info').catch(() => saves); // the backup made before this run
    draw();
  });
  ctx.help(t('play.intro'));
  draw();
}
