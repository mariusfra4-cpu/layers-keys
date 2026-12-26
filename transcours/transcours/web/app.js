"use strict";
/* Interface de Transcours : bibliothèque + lecteur. Tout reste sur ton PC (127.0.0.1). */

const $ = (sel, root = document) => root.querySelector(sel);
const view = $("#view");
let state = null;          // dernier état reçu du logiciel
let stateKey = "";
let filter = "all";
let searchQuery = "";
let player = null;         // lecteur ouvert

const TINTS = ["#2A3140", "#33283A", "#24352F", "#3A3125", "#2B2F3F", "#3A2A2A", "#263238", "#352B3D"];
const STAGE_LABELS = { preparation: "Préparation", isolation: "Isolation de la voix", transcription: "Transcription", traduction: "Traduction", voix: "Voix française", fond: "Retrait de sa voix", "sous-titres": "Sous-titres" };
const STEP_ORDER = ["isolation", "transcription", "traduction", "voix", "fond", "sous-titres"];

function esc(s) {
  return String(s ?? "").replace(/[&<>"']/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[c]));
}
function fmtTime(t) {
  t = Math.max(0, Math.floor(t || 0));
  const h = Math.floor(t / 3600), m = Math.floor((t % 3600) / 60), s = t % 60;
  return (h ? h + ":" + String(m).padStart(2, "0") : m) + ":" + String(s).padStart(2, "0");
}
function fmtDuration(t) {
  if (!t) return "";
  const m = Math.round(t / 60);
  return m >= 60 ? `${Math.floor(m / 60)} h ${String(m % 60).padStart(2, "0")}` : `${m} min`;
}
function hashTint(id) {
  let h = 0;
  for (const c of id) h = (h * 31 + c.charCodeAt(0)) >>> 0;
  return TINTS[h % TINTS.length];
}
function toast(msg) {
  const t = $("#toast");
  t.textContent = msg;
  t.classList.add("show");
  clearTimeout(toast.timer);
  toast.timer = setTimeout(() => t.classList.remove("show"), 3200);
}
async function api(path, body) {
  const opts = body === undefined ? {} : { method: "POST", headers: { "Content-Type": "application/json" }, body: JSON.stringify(body) };
  const r = await fetch(path, opts);
  if (!r.ok) throw new Error("Erreur " + r.status);
  return r.json();
}

/* ------------------------------------------------------------------ état */
async function refresh() {
  try {
    const s = await api("/api/state");
    const key = JSON.stringify(s);
    if (key !== stateKey) {
      stateKey = key;
      state = s;
      onState();
    }
  } catch (e) {
    /* le logiciel redémarre : on réessaie au prochain tour */
  }
}
function onState() {
  if (route().name === "player") {
    if (player) player.update(); else render();
  } else {
    renderLibrary();
  }
}

/* ------------------------------------------------------------------ navigation */
function route() {
  const m = location.hash.match(/^#\/lecture\/([0-9a-f]+)(?:\/(\d+(?:\.\d+)?))?/);
  return m ? { name: "player", id: m[1], t: m[2] ? parseFloat(m[2]) : 0 } : { name: "library" };
}
function render() {
  const r = route();
  $("#nav-lib").classList.toggle("active", r.name === "library");
  $("#nav-player").classList.toggle("hidden", r.name !== "player");
  $("#nav-player").classList.toggle("active", r.name === "player");
  if (player && (r.name !== "player" || player.id !== r.id)) { player.destroy(); player = null; }
  if (!state) { view.innerHTML = '<p class="muted">Chargement…</p>'; return; }
  if (r.name === "player") {
    const it = state.items.find((i) => i.id === r.id);
    if (!it || it.status !== "done") { location.hash = "#/"; return; }
    if (!player) player = new Player(it, r.t);
    else if (r.t) player.seek(r.t);
  } else {
    renderLibrary(true);
  }
}
window.addEventListener("hashchange", render);

/* ------------------------------------------------------------------ bibliothèque */
let libBuilt = false;
function renderLibrary(force) {
  if (route().name !== "library" || !state) return;
  if (!libBuilt || force || !$("#lib-courses")) buildLibrary();
  $("#lib-queue").innerHTML = queueHtml();
  $("#lib-courses").innerHTML = coursesHtml();
  $("#lib-filters").innerHTML = filtersHtml();
}

function buildLibrary() {
  libBuilt = true;
  const native = state.native_dialogs;
  view.innerHTML = `
  <div class="lib-head">
    <h1>Ma bibliothèque de cours</h1>
    <p class="lead">Ajoute tes cours téléchargés : chaque vidéo est transcrite, traduite, doublée en français et sous-titrée, automatiquement, l'une après l'autre. Tout se fait sur ton PC, sans internet.</p>
  </div>
  <div class="lib-top">
    <div class="drop" id="drop">
      <div class="drop-icon"><svg width="26" height="26" viewBox="0 0 24 24" fill="none" stroke="#C6F432" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M12 16V4"/><path d="M7 9l5-5 5 5"/><path d="M4 16v3a1 1 0 0 0 1 1h14a1 1 0 0 0 1-1v-3"/></svg></div>
      <span class="drop-title">Glisse ici une vidéo ou un dossier entier</span>
      <span class="muted">MP4, MKV, MOV, AVI, MP3… La langue de chaque cours est détectée toute seule.</span>
      ${native ? `<div class="drop-actions">
        <button class="btn btn-primary" data-pick="folder">Choisir un dossier</button>
        <button class="btn" data-pick="files">Choisir des vidéos</button>
      </div>` : `<form class="path-form" id="path-form">
        <label class="sr-only" for="path-input">Chemin d'un fichier ou d'un dossier</label>
        <input id="path-input" placeholder="Colle ici le chemin d'un dossier, ex. D:\\Cours\\Marketing">
        <button class="btn btn-primary">Ajouter</button>
      </form>`}
    </div>
    <div class="card queue" id="lib-queue"></div>
  </div>
  <div id="lib-results"></div>
  <div class="courses-head">
    <h2 style="font-size:22px">Mes cours</h2>
    <div class="seg" id="lib-filters"></div>
  </div>
  <div id="lib-courses"></div>`;

  view.querySelectorAll("[data-pick]").forEach((b) => b.addEventListener("click", async () => {
    const r = await api("/api/add", { pick: b.dataset.pick });
    if (r.added) toast(`${r.added} vidéo${r.added > 1 ? "s" : ""} ajoutée${r.added > 1 ? "s" : ""} à la file`);
    refresh();
  }));
  const pf = $("#path-form");
  if (pf) pf.addEventListener("submit", async (e) => {
    e.preventDefault();
    const v = $("#path-input").value.trim();
    if (!v) return;
    const r = await api("/api/add", { paths: [v] });
    if (r.missing.length) toast("Ce chemin est introuvable");
    else toast(r.added ? `${r.added} vidéo(s) ajoutée(s)` : "Aucune nouvelle vidéo trouvée ici");
    $("#path-input").value = "";
    refresh();
  });
  const drop = $("#drop");
  ["dragenter", "dragover"].forEach((ev) => drop.addEventListener(ev, (e) => { e.preventDefault(); drop.classList.add("over"); }));
  ["dragleave", "drop"].forEach((ev) => drop.addEventListener(ev, (e) => { e.preventDefault(); drop.classList.remove("over"); }));
  drop.addEventListener("drop", () => { toast("Ajout en cours…"); setTimeout(refresh, 800); });

  if (searchQuery) runSearch();
}

function queueHtml() {
  const items = state.items;
  const cur = items.find((i) => i.id === state.current);
  const waiting = items.filter((i) => i.status === "queued").sort((a, b) => a.added - b.added);
  const exporting = items.find((i) => i.export && (i.export.status === "running"));
  const pauseBtn = `<button class="btn btn-small" data-act="pause">${state.paused ? "Reprendre" : "Mettre en pause"}</button>`;
  let body;
  if (exporting) {
    body = `<div><b>Export de la vidéo doublée :</b> ${esc(exporting.title)}</div>
      <div class="bar"><i style="width:${Math.round((exporting.export.progress || 0) * 100)}%"></i></div>`;
  } else if (cur && cur.status === "processing") {
    const idx = STEP_ORDER.indexOf(cur.stage);
    const steps = STEP_ORDER.map((st, i) => {
      let pct = 0, label = "En attente", color = "var(--dim)";
      if (idx > i || (cur.stage === "sous-titres" && i < STEP_ORDER.length - 1)) { pct = 100; label = "Terminé"; color = "var(--lime)"; }
      if (cur.stage === st) { pct = Math.round((cur.progress || 0) * 100); label = `${pct} %`; color = "var(--text)"; }
      if (cur.stage === "preparation" && i === 0) { label = "Préparation…"; color = "var(--text)"; }
      if ((st === "voix" || st === "fond") && cur.lang === "fr") { pct = 100; label = "Déjà en français"; }
      return `<div class="step"><div class="bar"><i style="width:${pct}%"></i></div><b>${STAGE_LABELS[st]}</b><span style="color:${color}">${label}</span></div>`;
    }).join("");
    body = `<div style="display:flex;justify-content:space-between;gap:12px;flex-wrap:wrap">
        <b>${esc(cur.title)}</b><span class="muted">${cur.lang_name ? esc(cur.lang_name) + " → Français · " : ""}${fmtDuration(cur.duration)}</span>
      </div><div class="steps">${steps}</div>`;
  } else if (state.paused && waiting.length) {
    body = `<p class="muted" style="margin:0">La traduction est en pause. ${waiting.length} vidéo(s) attendent.</p>`;
  } else if (waiting.length) {
    body = `<p class="muted" style="margin:0">Démarrage…</p>`;
  } else {
    body = `<p class="muted" style="margin:0">Rien en cours. Ajoute des cours pour lancer la traduction.</p>`;
  }
  const next = waiting.filter((i) => i.id !== state.current).slice(0, 4)
    .map((i) => `<div class="queue-row"><span>${esc(i.title)}</span><span class="muted">En file</span></div>`).join("");
  const more = waiting.length > 4 ? `<div class="muted">+ ${waiting.length - 4} autre(s)</div>` : "";
  return `<div class="queue-head"><h2>En cours de traduction</h2>${(waiting.length || cur) ? pauseBtn : ""}</div>
    ${body}
    ${next ? `<div class="queue-list">${next}${more}</div>` : ""}
    <div class="muted" style="font-size:12px">Le logiciel tourne en priorité basse : tu peux utiliser ton PC normalement pendant ce temps.</div>`;
}

function statusOf(i) {
  if (i.status === "done") return { kind: "ready", pct: 100, text: "Prêt en français", color: "var(--lime)" };
  if (i.status === "error") return { kind: "error", pct: 0, text: "Erreur", color: "var(--red)" };
  if (i.status === "processing") {
    const idx = Math.max(0, STEP_ORDER.indexOf(i.stage));
    const pct = Math.round(((idx + (i.progress || 0)) / STEP_ORDER.length) * 100);
    return { kind: "doing", pct, text: `${STAGE_LABELS[i.stage] || "En cours"} ${pct} %`, color: "var(--text)" };
  }
  return { kind: "doing", pct: 0, text: state.paused ? "En pause" : "En file", color: "var(--dim)" };
}

function filtersHtml() {
  const opts = [["all", "Tous"], ["ready", "Prêts"], ["doing", "En cours"], ["error", "Erreurs"]];
  return opts.map(([id, label]) => `<button data-filter="${id}" class="${filter === id ? "on" : ""}">${label}</button>`).join("");
}

function coursesHtml() {
  const items = state.items.filter((i) => filter === "all" || statusOf(i).kind === filter)
    .filter((i) => !searchQuery || i.title.toLowerCase().includes(searchQuery.toLowerCase()));
  if (!state.items.length) return `<div class="empty">Ta bibliothèque est vide. Ajoute un dossier de cours pour commencer.</div>`;
  if (!items.length) return `<div class="empty">Aucun cours ici.</div>`;
  const groups = new Map();
  items.forEach((i) => { if (!groups.has(i.group)) groups.set(i.group, []); groups.get(i.group).push(i); });
  return [...groups.entries()].map(([g, list]) => `<section class="group"><h3>${esc(g)}</h3><div class="grid">${list.map(cardHtml).join("")}</div></section>`).join("");
}

function cardHtml(i) {
  const st = statusOf(i);
  const lang = i.lang ? i.lang.toUpperCase() : "…";
  const ready = i.status === "done";
  const actions = [];
  if (ready) actions.push(`<a class="btn btn-small btn-primary" href="#/lecture/${i.id}">Regarder</a>`);
  if (i.status === "error") actions.push(`<button class="btn btn-small" data-act="retry" data-id="${i.id}">Réessayer</button>`);
  actions.push(`<button class="btn btn-small" data-act="remove" data-id="${i.id}" aria-label="Retirer ${esc(i.title)} de la bibliothèque">Retirer</button>`);
  return `<article class="course">
    <a class="thumb" style="background:${hashTint(i.id)}" ${ready ? `href="#/lecture/${i.id}"` : 'tabindex="-1"'} aria-label="${esc(i.title)}">
      <span class="thumb-badge">${lang} → FR</span>
      <span class="thumb-play"><svg width="18" height="18" viewBox="0 0 24 24" fill="#ECEDEF" aria-hidden="true"><path d="M7 4.5v15l13-7.5z"/></svg></span>
    </a>
    <div class="course-body">
      <span class="course-title">${esc(i.title)}</span>
      <span class="muted" style="font-size:12px">${[fmtDuration(i.duration), i.lang_name].filter(Boolean).map(esc).join(" · ") || "Analyse à venir"}</span>
      <div class="course-status"><div class="bar"><i style="width:${st.pct}%"></i></div><span style="color:${st.color}">${st.text}</span></div>
      ${i.status === "error" ? `<span class="error-text" style="font-size:12px">${esc(i.error)}</span>` : ""}
      <div class="course-actions">${actions.join("")}</div>
    </div>
  </article>`;
}

view.addEventListener("click", (e) => { if (route().name === "library") onLibraryClick(e); });
async function onLibraryClick(e) {
  const f = e.target.closest("[data-filter]");
  if (f) { filter = f.dataset.filter; renderLibrary(); return; }
  const b = e.target.closest("[data-act]");
  if (!b) {
    const res = e.target.closest("[data-seek]");
    if (res) location.hash = `#/lecture/${res.dataset.id}/${res.dataset.seek}`;
    return;
  }
  const act = b.dataset.act;
  if (act === "pause") await api("/api/pause", { paused: !state.paused });
  if (act === "retry") await api(`/api/item/${b.dataset.id}/retry`, {});
  if (act === "remove") {
    const it = state.items.find((x) => x.id === b.dataset.id);
    if (!confirm(`Retirer « ${it ? it.title : ""} » de la bibliothèque ?\nTa vidéo d'origine n'est pas supprimée.`)) return;
    await api(`/api/item/${b.dataset.id}/remove`, {});
  }
  refresh();
}

/* recherche dans les titres et dans ce qui est dit */
let searchTimer;
$("#search").addEventListener("input", (e) => {
  searchQuery = e.target.value.trim();
  clearTimeout(searchTimer);
  searchTimer = setTimeout(() => {
    if (route().name !== "library") location.hash = "#/";
    else { renderLibrary(); runSearch(); }
  }, 250);
});
async function runSearch() {
  const box = $("#lib-results");
  if (!box) return;
  if (searchQuery.length < 2) { box.innerHTML = ""; return; }
  const { results } = await api("/api/search?q=" + encodeURIComponent(searchQuery));
  box.innerHTML = results.length ? `<h2 style="margin-bottom:12px">Phrases trouvées dans tes cours</h2><div class="results">${results.map((r) =>
    `<button class="result" data-seek="${r.start}" data-id="${r.id}"><time>${fmtTime(r.start)}</time><span><b>${esc(r.title)}</b><br><span class="muted">${esc(r.fr)}</span></span></button>`).join("")}</div>` : "";
}

/* ------------------------------------------------------------------ lecteur */
class Player {
  constructor(item, startAt) {
    this.id = item.id;
    this.item = item;
    this.sentences = [];
    this.audioMode = item.voice_file ? "fr" : "orig";
    this.subMode = "both";
    this.voiceChoice = item.voice;
    this.active = -1;
    this.lastUserScroll = 0;
    this.build(startAt);
    this.load();
  }

  build(startAt) {
    const it = this.item;
    const isVideo = !!it.video_codec;
    view.innerHTML = `
    <div class="player">
      <section class="player-main">
        <div style="display:flex;flex-direction:column;gap:8px">
          <span class="crumbs"><a href="#/">Bibliothèque</a> · ${esc(it.group)}</span>
          <h1 style="font-size:28px">${esc(it.title)}</h1>
          <div class="chips">
            <span class="chip">Langue d'origine : ${esc(it.lang_name || "?")}</span>
            <span class="chip chip-lime">${it.lang === "fr" ? "Déjà en français" : "Traduit en français"}</span>
            <span class="chip">${fmtDuration(it.duration)}</span>
          </div>
        </div>
        <div class="stage" id="stage">
          <video id="video" preload="auto" playsinline src="/media/${it.id}/source"></video>
          ${isVideo ? "" : '<div class="audio-only">Cours audio</div>'}
          <div class="stage-badge"><span class="dot"></span><span id="badge"></span></div>
          <div class="subs"><span class="sub-fr hidden" id="sub-fr"></span><span class="sub-orig hidden" id="sub-orig"></span></div>
        </div>
        <div class="card controls">
          <div class="timeline">
            <span id="t-cur">0:00</span>
            <input type="range" id="seek" min="0" max="${Math.max(1, it.duration || 1)}" step="0.1" value="0" aria-label="Position dans la vidéo">
            <span>${fmtTime(it.duration)}</span>
          </div>
          <div class="ctrl-row">
            <div class="ctrl-group">
              <button class="round" id="back10" aria-label="Reculer de 10 secondes" title="Reculer de 10 s (←)"><svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M3 12a9 9 0 1 0 3-6.7L3 8"/><path d="M3 3v5h5"/></svg></button>
              <button class="round round-main" id="play" aria-label="Lecture ou pause" title="Lecture / pause (espace)"></button>
              <button class="round" id="fwd10" aria-label="Avancer de 10 secondes" title="Avancer de 10 s (→)"><svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M21 12a9 9 0 1 1-3-6.7L21 8"/><path d="M21 3v5h-5"/></svg></button>
              <label class="sr-only" for="speed">Vitesse</label>
              <select id="speed">${[0.75, 1, 1.25, 1.5, 1.75, 2].map((v) => `<option value="${v}" ${v === 1 ? "selected" : ""}>Vitesse ${String(v).replace(".", ",")}×</option>`).join("")}</select>
              <button class="round" id="full" aria-label="Plein écran" title="Plein écran (F)"><svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" aria-hidden="true"><path d="M4 9V4h5M20 9V4h-5M4 15v5h5M20 15v5h-5"/></svg></button>
            </div>
            <div class="ctrl-group" style="gap:18px;flex-wrap:wrap">
              <div class="ctrl-col"><span class="label">Audio</span><div class="seg" id="audio-seg"></div></div>
              <div class="ctrl-col"><span class="label">Sous-titres</span><div class="seg" id="sub-seg"></div></div>
              <div class="ctrl-col"><label class="label" for="vol">Volume</label><input type="range" id="vol" min="0" max="1" step="0.05" value="1" style="width:110px;height:34px"></div>
            </div>
          </div>
        </div>
      </section>
      <aside class="player-side">
        <div class="card">
          <div style="display:flex;justify-content:space-between;align-items:baseline;gap:8px">
            <h2>Transcription synchronisée</h2><span class="muted" style="font-size:12px;white-space:nowrap">Clique pour y aller</span>
          </div>
          <div class="transcript" id="transcript"><p class="muted">Chargement…</p></div>
        </div>
        <div class="card" id="voice-card"></div>
        <div class="card" id="export-card"></div>
      </aside>
    </div>`;

    this.video = $("#video");
    this.video.addEventListener("loadedmetadata", () => { if (startAt) this.seek(startAt); }, { once: true });
    this.fr = null;
    this.setupFrAudio();

    const v = this.video;
    $("#play").addEventListener("click", () => this.toggle());
    $("#back10").addEventListener("click", () => this.seek(v.currentTime - 10));
    $("#fwd10").addEventListener("click", () => this.seek(v.currentTime + 10));
    $("#speed").addEventListener("change", (e) => { v.playbackRate = parseFloat(e.target.value); this.sync(); });
    $("#vol").addEventListener("input", () => this.applyAudio());
    $("#full").addEventListener("click", () => {
      if (document.fullscreenElement) document.exitFullscreen(); else $("#stage").requestFullscreen().catch(() => {});
    });
    $("#stage").addEventListener("click", (e) => { if (e.target === v || e.target.closest(".subs")) this.toggle(); });
    $("#stage").addEventListener("dblclick", () => $("#full").click());
    const seek = $("#seek");
    seek.addEventListener("input", () => { this.dragging = true; $("#t-cur").textContent = fmtTime(seek.value); });
    seek.addEventListener("change", () => { this.dragging = false; this.seek(parseFloat(seek.value)); });
    ["play", "pause", "seeked", "ratechange", "waiting", "playing"].forEach((ev) => v.addEventListener(ev, () => { this.sync(); this.drawPlay(); }));
    v.addEventListener("timeupdate", () => this.tick());
    v.addEventListener("error", () => toast("Impossible de lire cette vidéo"));
    $("#transcript").addEventListener("wheel", () => { this.lastUserScroll = Date.now(); }, { passive: true });
    $("#transcript").addEventListener("click", (e) => {
      const b = e.target.closest("[data-i]");
      if (b) { this.seek(this.sentences[+b.dataset.i].start); if (v.paused) this.toggle(); }
    });
    this.onKey = (e) => {
      if (e.target.closest("input, select, textarea") || $("#settings").open) return;
      if (e.code === "Space") { e.preventDefault(); this.toggle(); }
      else if (e.code === "ArrowLeft") this.seek(v.currentTime - 5);
      else if (e.code === "ArrowRight") this.seek(v.currentTime + 5);
      else if (e.key === "f" || e.key === "F") $("#full").click();
    };
    document.addEventListener("keydown", this.onKey);
    this.timer = setInterval(() => this.sync(), 400);
    this.duckTimer = setInterval(() => this.duck(false), 50);
    this.drawPlay();
    this.drawSegs();
    this.drawSide();
  }

  setupFrAudio() {
    for (const a of [this.fr, this.bg]) if (a) { a.pause(); a.src = ""; }
    this.fr = null;
    this.bg = null;
    if (this.item.voice_file) {
      this.fr = new Audio(`/media/${this.id}/${this.item.voice_file}`);
      this.fr.preload = "auto";
      if (this.item.fond_file) {  // son d'origine sans la voix de l'intervenant
        this.bg = new Audio(`/media/${this.id}/${this.item.fond_file}`);
        this.bg.preload = "auto";
      }
    } else if (this.audioMode !== "orig") {
      this.audioMode = "orig";
    }
    this.applyAudio();
  }

  async load() {
    const data = await api(`/api/item/${this.id}/transcript`);
    this.sentences = data.sentences || [];
    this.speech = data.speech || [];
    $("#transcript").innerHTML = this.sentences.map((s, i) =>
      `<button class="line" data-i="${i}"><time>${fmtTime(s.start)}</time><span><span class="line-fr">${esc(s.fr)}</span>${this.item.lang !== "fr" ? `<span class="line-en">${esc(s.text)}</span>` : ""}</span></button>`).join("")
      || '<p class="muted">Aucune phrase.</p>';
    this.tick();
  }

  toggle() {
    if (this.video.paused) this.video.play().catch(() => {}); else this.video.pause();
  }
  seek(t) {
    const v = this.video;
    v.currentTime = Math.min(Math.max(0, t), (v.duration || this.item.duration || t) - 0.05);
    this.sync(true);
    this.tick();
  }

  frActive() { return this.fr && this.audioMode !== "orig"; }
  /* en mode « Voix française », on joue le fond sans sa voix à la place du son de la vidéo */
  bgActive() { return this.bg && this.audioMode === "fr"; }

  applyAudio() {
    const v = this.video;
    if (!v) return;
    v.muted = !!this.bgActive();
    if (this.fr) this.fr.volume = this.userVol();
    if (!this.frActive() && this.fr) this.fr.pause();
    if (!this.bgActive() && this.bg) this.bg.pause();
    this.duck(true);
    const badges = { fr: this.bg ? "Voix française seule · piano et musique conservés" : "Doublage français · piano et musique conservés", orig: this.item.lang === "fr" ? "Audio original (français)" : "Audio original", mix: "Français + original en fond" };
    $("#badge").textContent = badges[this.audioMode];
    this.sync(true);
  }

  userVol() { return parseFloat(($("#vol") || {}).value || 1); }

  /* Le son d'origine (piano, musique…) reste à plein volume ; il ne baisse que pendant que la voix française parle. */
  inSpeech(t) {
    const S = this.speech || [];
    let lo = 0, hi = S.length - 1;
    while (lo <= hi) {
      const mid = (lo + hi) >> 1;
      if (S[mid][1] + 0.25 < t) lo = mid + 1;
      else if (S[mid][0] - 0.15 > t) hi = mid - 1;
      else return true;
    }
    return false;
  }

  duck(instant) {
    const v = this.video;
    if (!v) return;
    const floor = state ? state.settings.original_volume : 0.45;
    let target = 1;
    if (this.frActive()) {
      if (this.audioMode === "mix") target = Math.max(floor, 0.6);
      else if (this.inSpeech(v.currentTime)) target = floor;
    }
    const g = this.gain ?? target;
    // baisse rapide quand la voix commence, remontée douce quand elle se tait
    this.gain = instant ? target : g + (target - g) * (target < g ? 0.5 : 0.18);
    if (Math.abs(this.gain - target) < 0.01) this.gain = target;
    const vol = Math.min(1, Math.max(0, this.userVol() * this.gain));
    if (this.bgActive()) this.bg.volume = vol; else v.volume = vol;
  }

  /* garde la voix française calée sur l'image */
  sync(force) {
    this.syncTrack(this.fr, this.frActive(), force, 0.25);
    this.syncTrack(this.bg, this.bgActive(), force, 0.12);
  }
  syncTrack(a, active, force, tol) {
    const v = this.video;
    if (!a || !v) return;
    if (!active || v.paused || v.seeking || v.readyState < 3) {
      if (!a.paused) a.pause();
      if (force && active) { try { a.currentTime = v.currentTime; } catch (e) {} }
      return;
    }
    a.playbackRate = v.playbackRate;
    if (a.duration && v.currentTime >= a.duration) { a.pause(); return; }
    if (force || Math.abs(a.currentTime - v.currentTime) > tol) {
      try { a.currentTime = v.currentTime; } catch (e) {}
    }
    if (a.paused) a.play().catch(() => {});
  }

  tick() {
    const t = this.video.currentTime;
    if (!this.dragging) { $("#seek").value = t; $("#t-cur").textContent = fmtTime(t); }
    // phrase en cours
    const S = this.sentences;
    let lo = 0, hi = S.length - 1, idx = -1;
    while (lo <= hi) { const mid = (lo + hi) >> 1; if (S[mid].start <= t) { idx = mid; lo = mid + 1; } else hi = mid - 1; }
    let show = idx;
    if (idx >= 0) {
      const s = S[idx], next = S[idx + 1];
      const until = Math.min(next ? next.start : Infinity, Math.max(s.end + 1.2, s.start + 2));
      if (t > until) show = -1;
    }
    const sf = $("#sub-fr"), so = $("#sub-orig");
    const cur = show >= 0 ? S[show] : null;
    sf.textContent = cur ? cur.fr : "";
    so.textContent = cur ? cur.text : "";
    sf.classList.toggle("hidden", !cur || this.subMode === "off");
    so.classList.toggle("hidden", !cur || this.subMode !== "both" || this.item.lang === "fr");
    if (idx !== this.active) {
      const box = $("#transcript");
      const old = box.querySelector(".line.on");
      if (old) old.classList.remove("on");
      const el = box.querySelector(`[data-i="${idx}"]`);
      if (el) {
        el.classList.add("on");
        if (Date.now() - this.lastUserScroll > 4000) {
          const top = el.offsetTop - box.offsetTop - box.clientHeight / 3;
          box.scrollTo({ top, behavior: "smooth" });
        }
      }
      this.active = idx;
    }
  }

  drawPlay() {
    const playing = !this.video.paused;
    $("#play").innerHTML = playing
      ? '<svg width="20" height="20" viewBox="0 0 24 24" fill="currentColor" aria-hidden="true"><rect x="6" y="5" width="4" height="14" rx="1"/><rect x="14" y="5" width="4" height="14" rx="1"/></svg>'
      : '<svg width="20" height="20" viewBox="0 0 24 24" fill="currentColor" aria-hidden="true"><path d="M7 4.5v15l13-7.5z"/></svg>';
  }

  drawSegs() {
    const audio = this.fr
      ? [["fr", "Voix française"], ["orig", "Original"], ["mix", "Les deux"]]
      : [["orig", this.item.lang === "fr" ? "Original (français)" : "Original"]];
    $("#audio-seg").innerHTML = audio.map(([id, l]) => `<button data-a="${id}" class="${this.audioMode === id ? "on" : ""}">${l}</button>`).join("");
    const subs = this.item.lang === "fr" ? [["fr", "Français"], ["off", "Aucun"]] : [["fr", "Français"], ["both", "FR + original"], ["off", "Aucun"]];
    if (this.item.lang === "fr" && this.subMode === "both") this.subMode = "fr";
    $("#sub-seg").innerHTML = subs.map(([id, l]) => `<button data-s="${id}" class="${this.subMode === id ? "on" : ""}">${l}</button>`).join("");
    $("#audio-seg").onclick = (e) => { const b = e.target.closest("[data-a]"); if (b) { this.audioMode = b.dataset.a; this.drawSegs(); this.applyAudio(); } };
    $("#sub-seg").onclick = (e) => { const b = e.target.closest("[data-s]"); if (b) { this.subMode = b.dataset.s; this.drawSegs(); this.tick(); } };
  }

  drawSide() {
    const it = this.item;
    const vc = $("#voice-card");
    if (it.lang === "fr") {
      vc.innerHTML = `<h2>Voix française</h2><p class="notice">Ce cours est déjà en français : la voix d'origine est conservée.</p>`;
    } else {
      const busy = it.status !== "done";
      vc.innerHTML = `<h2>Voix française</h2>
        ${state.voices.map((v) => `<button class="voice-opt ${this.voiceChoice === v.id ? "on" : ""}" data-v="${v.id}" ${busy ? "disabled" : ""}>
          <span class="radio-dot"></span><span><b style="font-size:13px">${esc(v.label)}</b><br><span class="muted" style="font-size:12px">${v.id === it.voice ? "Utilisée pour ce cours" : "Clique puis « Appliquer »"}</span></span></button>`).join("")}
        ${this.voiceChoice !== it.voice && !busy ? `<div class="side-actions"><button class="btn btn-primary" id="apply-voice">Appliquer cette voix</button></div>` : ""}
        <p class="notice">La voix suit le rythme de l'intervenant : quand il parle vite, elle accélère légèrement pour rester synchronisée.</p>`;
      vc.querySelectorAll("[data-v]").forEach((b) => b.addEventListener("click", () => { this.voiceChoice = b.dataset.v; this.drawSide(); }));
      const ap = $("#apply-voice");
      if (ap) ap.addEventListener("click", async () => {
        await api(`/api/item/${it.id}/voice`, { voice: this.voiceChoice });
        toast("Nouvelle voix en préparation : le cours sera prêt dans quelques minutes");
        location.hash = "#/";
      });
    }
    const ex = it.export || {};
    const ec = $("#export-card");
    let status = "";
    if (ex.status === "queued") status = `<p class="notice">Export en attente…</p>`;
    if (ex.status === "running") status = `<div class="bar" style="margin-top:12px"><i style="width:${Math.round((ex.progress || 0) * 100)}%"></i></div><p class="notice">Création de la vidéo doublée… ${Math.round((ex.progress || 0) * 100)} %</p>`;
    if (ex.status === "done") status = `<p class="notice">Vidéo prête dans le dossier « Transcours (français) », à côté de ta vidéo d'origine. Elle contient la voix française, la voix originale et les sous-titres.</p><div class="side-actions"><button class="btn" id="open-export">Ouvrir le dossier</button></div>`;
    if (ex.status === "error") status = `<p class="notice error-text">${esc(ex.error)}</p>`;
    const running = ex.status === "queued" || ex.status === "running";
    ec.innerHTML = `<h2>Exporter</h2>
      <div class="side-actions">
        <button class="btn" id="do-export" ${running ? "disabled" : ""}>${it.video_codec ? "Vidéo doublée (.mp4)" : "Audio doublé (.m4a)"}</button>
        <a class="btn" href="/media/${it.id}/francais.srt?dl=1" download>Sous-titres (.srt)</a>
        <a class="btn" href="/media/${it.id}/transcription_fr.txt?dl=1" download>Transcription (.txt)</a>
      </div>${status}`;
    $("#do-export").addEventListener("click", async () => { await api(`/api/item/${it.id}/export`, {}); toast("Export lancé"); refresh(); });
    const oe = $("#open-export");
    if (oe) oe.addEventListener("click", () => api(`/api/item/${it.id}/open-export`, {}));
  }

  update() {
    const it = state.items.find((i) => i.id === this.id);
    if (!it) { location.hash = "#/"; return; }
    const changedVoice = it.voice_file !== this.item.voice_file || it.fond_file !== this.item.fond_file;
    const changed = JSON.stringify(it) !== JSON.stringify(this.item);
    this.item = it;
    if (changedVoice) { this.setupFrAudio(); this.drawSegs(); this.load(); }
    if (changed) this.drawSide();
  }

  destroy() {
    clearInterval(this.timer);
    clearInterval(this.duckTimer);
    document.removeEventListener("keydown", this.onKey);
    for (const a of [this.fr, this.bg]) if (a) { a.pause(); a.src = ""; }
    if (this.video) { this.video.pause(); this.video.removeAttribute("src"); this.video.load(); }
    libBuilt = false;
  }
}

/* ------------------------------------------------------------------ réglages */
$("#open-settings").addEventListener("click", () => {
  if (!state) return;
  const s = state.settings;
  $("#set-voice").innerHTML = state.voices.map((v) =>
    `<label class="radio"><input type="radio" name="voice" value="${v.id}" ${s.voice === v.id ? "checked" : ""}><span><b>${esc(v.label)}</b></span></label>`).join("");
  $("#set-quality").innerHTML = state.qualities.map((q) =>
    `<label class="radio"><input type="radio" name="quality" value="${q.id}" ${s.quality === q.id ? "checked" : ""} ${q.installed ? "" : "disabled"}><span><b>${esc(q.label)}</b>${q.installed ? "" : "<small>Non installé (voir le fichier LISEZMOI)</small>"}</span></label>`).join("");
  document.querySelectorAll('input[name="cpu"]').forEach((r) => { r.checked = r.value === s.cpu_share; });
  $("#set-gpu").checked = !!s.use_gpu;
  $("#set-orig").value = s.original_volume;
  $("#set-remove").checked = s.remove_voice !== false;
  $("#settings").showModal();
});
$("#save-settings").addEventListener("click", async (e) => {
  e.preventDefault();
  const pick = (name) => (document.querySelector(`input[name="${name}"]:checked`) || {}).value;
  await api("/api/settings", {
    voice: pick("voice"), quality: pick("quality"), cpu_share: pick("cpu"),
    use_gpu: $("#set-gpu").checked, remove_voice: $("#set-remove").checked, original_volume: parseFloat($("#set-orig").value),
  });
  $("#settings").close();
  toast("Réglages enregistrés");
  refresh();
});

/* un fichier lâché hors de la zone ne doit jamais remplacer la page */
["dragover", "drop"].forEach((ev) => window.addEventListener(ev, (e) => e.preventDefault()));

/* ------------------------------------------------------------------ démarrage */
(async function start() {
  await refresh();
  render();
  setInterval(refresh, 1500);
})();
