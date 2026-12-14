/* Clodex — interface de chat. Communique avec le moteur C++ via WebView2
   (window.chrome.webview). Ouverte dans un navigateur, elle utilise un
   backend de démonstration pour pouvoir être testée et revue. */
'use strict';

// ------------------------------------------------------------------ outils
const $ = (sel, root = document) => root.querySelector(sel);
const el = (tag, cls, html) => {
  const e = document.createElement(tag);
  if (cls) e.className = cls;
  if (html != null) e.innerHTML = html;
  return e;
};
const esc = (s) => String(s ?? '').replace(/[&<>"']/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));
const icon = (name, cls = '') => `<svg class="icon ${cls}" aria-hidden="true"><use href="#i-${name}"/></svg>`;
// Vrais logos : Claude, et OpenAI pour Codex.
const brand = (agent, cls = '') => `<svg class="alogo alogo-${agent} ${cls}" aria-hidden="true"><use href="#i-logo-${agent === 'codex' ? 'openai' : 'claude'}"/></svg>`;
const AGENTS = { claude: 'Claude', codex: 'Codex' };

// ------------------------------------------------------------------ langue
// Celle de Windows : le moteur la donne à WebView2 (navigator.language). Aperçu : ?lang=fr|en.
const LANG = (new URLSearchParams(location.search).get('lang') || navigator.language || 'fr').toLowerCase().startsWith('fr') ? 'fr' : 'en';
const EN = LANG === 'en';
const L = (fr, en) => (EN ? en : fr);
const LOCALE = EN ? (/^en/i.test(navigator.language) ? navigator.language : 'en-US') : 'fr-FR';
document.documentElement.lang = LANG;
// Noms d'outils envoyés par le moteur (identifiants stables, en français) et leur libellé anglais.
const TOOL_EN = {
  Commande: 'Command', Lecture: 'Read', 'Création': 'Create', Modification: 'Edit', Recherche: 'Search',
  Fichiers: 'Files', 'Page web': 'Web page', 'Recherche web': 'Web search', 'Tâches': 'Tasks', 'Sous-agent': 'Subagent', Outil: 'Tool',
};
const toolName = (n) => (EN && TOOL_EN[n]) || n;
const STATIC_EN = {
  'Aide et raccourcis': 'Help and shortcuts', 'Aide et raccourcis (F1)': 'Help and shortcuts (F1)',
  'Masquer la barre latérale': 'Hide sidebar', 'Masquer la barre latérale (Ctrl+B)': 'Hide sidebar (Ctrl+B)',
  'Nouvelle conversation': 'New conversation', 'Rechercher': 'Search', 'Rechercher une conversation': 'Search conversations',
  'Historique': 'History', 'État de Claude et de Codex : ouvrir la vérification': 'Claude and Codex status: open the setup check',
  "Revérifier l'installation et les abonnements": 'Check the installation and plans again',
  'Afficher les conversations': 'Show conversations', 'Afficher la barre latérale (Ctrl+B)': 'Show sidebar (Ctrl+B)',
  'Renommer : double-clic ou F2': 'Rename: double-click or F2', 'Choisir un dossier': 'Choose a folder',
  'Revue': 'Review', 'Sur quoi travaille-t-on ?': 'What are we working on?', 'Exemples de tâches': 'Example tasks',
  'Ajouter les tests manquants': 'Add the missing tests', 'Corriger les tests qui échouent': 'Fix the failing tests', 'Expliquer le projet': 'Explain the project',
  "Ajoute des tests unitaires pour le code qui n'en a pas encore": 'Add unit tests for the code that has none yet',
  'Lance les tests, trouve pourquoi ils échouent et corrige les bugs': 'Run the tests, find out why they fail and fix the bugs',
  "Explique l'architecture du projet et ses points faibles": "Explain the project's architecture and its weak spots",
  'Configuration incomplète': 'Setup incomplete', 'Corriger': 'Fix', 'Commandes': 'Commands',
  '↑↓ choisir · ←→ agent · Entrée': '↑↓ choose · ←→ agent · Enter',
  'Ajouter des fichiers ou choisir le dossier': 'Add files or choose the folder', 'Ajouter': 'Add',
  'Décrivez une tâche ou posez une question.': 'Describe a task or ask a question.', 'Message aux agents': 'Message to the agents',
  'Dicter': 'Dictate', 'Envoyer': 'Send', 'Arrêter les agents': 'Stop the agents', 'Arrêter les agents (Échap)': 'Stop the agents (Esc)',
  'Rôles et revue': 'Roles and review', 'Qui fait quoi ?': 'Who does what?', 'Architecte': 'Architect', 'Planifie et relit': 'Plans and reviews',
  'Inverser les rôles': 'Swap roles', 'Développeur': 'Developer', 'Écrit le code et lance les tests': 'Writes the code and runs the tests',
  'Cycles de revue maximum': 'Maximum review cycles', 'Un cycle de moins': 'One cycle fewer', 'Un cycle de plus': 'One cycle more',
  'Préparation de Clodex': 'Getting Clodex ready', 'Vérification de Claude Code, de Codex et de vos abonnements…': 'Checking Claude Code, Codex and your plans…',
  'Revérifier': 'Check again', 'Tout installer et connecter': 'Install and sign in to everything', 'Continuer': 'Continue',
  'Joindre des fichiers': 'Attach files', 'Dossier du projet…': 'Project folder…', 'Limites et contexte': 'Limits and context',
  'Comment Clodex fait travailler les deux agents': 'How Clodex makes the two agents work together',
  "L'architecte lit le projet et écrit un plan": 'The architect reads the project and writes a plan',
  'Le développeur écrit le code et lance les tests': 'The developer writes the code and runs the tests',
  "L'architecte relit. S'il demande des corrections, le développeur corrige, puis nouvelle revue, jusqu'à l'approbation ou la limite de cycles":
    'The architect reviews. If changes are requested, the developer fixes them, then a new review, until approval or the cycle limit',
  'Rôles': 'Roles', 'Qui planifie et qui code. Le bouton en haut à droite les inverse et règle le nombre de cycles de revue':
    'Who plans and who codes. The button at the top right swaps them and sets the number of review cycles',
  'Le temps de réflexion accordé au modèle : plus il est élevé, plus la réponse est soignée, plus elle est lente et plus elle consomme vos limites':
    'How long the model may think: the higher it is, the more careful, the slower, and the more of your limits it uses',
  'Limites': 'Limits', 'La part de votre abonnement utilisée sur la session de 5 h. Cliquez sur les pourcentages pour la semaine et le contexte':
    'The share of your plan used in the 5-hour session. Click the percentages for the week and the context',
  'Tapez / dans la saisie pour les commandes de Claude et de Codex': 'Type / in the message box for Claude and Codex commands',
  'Barre latérale': 'Sidebar', 'Échap': 'Esc', 'Renommer': 'Rename', 'Annuler une suppression': 'Undo a deletion', 'Cette aide': 'This help', 'Fermer': 'Close',
};
// Les textes de index.html sont en français : en anglais, chaque texte connu est remplacé au démarrage.
if (EN) {
  const tr = (s) => { const k = s.trim(); return STATIC_EN[k] ? s.replace(k, STATIC_EN[k]) : s; };
  const walk = document.createTreeWalker(document.body, NodeFilter.SHOW_TEXT);
  for (let n; (n = walk.nextNode());) if (n.nodeValue.trim()) n.nodeValue = tr(n.nodeValue);
  for (const e of document.querySelectorAll('[aria-label], [data-tip], [placeholder], [title], [data-example]')) {
    for (const a of ['aria-label', 'data-tip', 'placeholder', 'title', 'data-example']) if (e.hasAttribute(a)) e.setAttribute(a, tr(e.getAttribute(a)));
  }
}
const other = (a) => (a === 'claude' ? 'codex' : 'claude');

// ------------------------------------------------------------------ état
const state = {
  checks: null,
  checking: true,
  checksShownOnce: false,
  models: null,
  defaults: { workspace: '', planner: 'claude', claudeModel: '', claudeEffort: '', codexModel: '', codexEffort: '', maxRounds: 3 },
  draft: null,          // réglages d'une conversation pas encore créée
  convs: [],
  running: new Set(),
  current: null,        // conversation affichée (objet complet)
  phase: {},            // convId -> {phase, label}
  status: {},           // msgId -> texte d'état
  fixing: null,
  openTools: new Set(),
  groupOpen: new Map(),
  limits: {},           // limites d'utilisation par agent
  commands: { claude: null, codex: null },
  voice: { state: 'idle', installed: false, progress: null, base: '', text: '', pending: 0 },
  attachments: [],
  queued: null,         // message tapé pendant un travail : part à la fin
  phaseStart: {},       // convId -> début de la phase en cours (temps écoulé)
};

// ------------------------------------------------------------------ pont
const host = window.chrome && window.chrome.webview;
const send = (msg) => (host ? host.postMessage(msg) : mock.receive(msg));
if (host) host.addEventListener('message', (e) => handle(e.data));

function settings() {
  return state.current ? state.current.settings : (state.draft || state.defaults);
}

function saveSettings(patch) {
  const s = { ...settings(), ...patch };
  if (state.current) {
    state.current.settings = s;
    send({ type: 'updateSettings', convId: state.current.id, settings: s });
  } else {
    state.draft = s;
    send({ type: 'updateSettings', settings: s });
  }
  renderHeader();
  renderPopover();
  renderMeta();
  renderEmpty();
  if (state.current && state.running.has(state.current.id)) toast(L('S\'appliquera au prochain message : le travail en cours garde ses réglages', 'Applies to the next message: the current work keeps its settings'));
}

// ------------------------------------------------------------------ messages du moteur
function handle(m) {
  switch (m.type) {
    case 'boot':
      state.defaults = m.defaults;
      state.draft = { ...m.defaults };
      renderHeader();
      renderThread();
      break;
    case 'checking':
      state.checking = true;
      if (!state.checks || !state.checks.ready) openChecks();
      renderChecks();
      break;
    case 'checks':
      state.checking = false;
      state.checks = m;
      state.autoFixing = !!m.autoFixing;
      renderChecks();
      renderEnv();
      if (m.ready && !state.fixing && !state.checksShownOnce) {
        state.checksShownOnce = true;
        setTimeout(closeChecks, 650);
      } else if (!m.ready) {
        openChecks();
      }
      break;
    case 'fixStart':
      state.fixing = m.id;
      logFix(`\n— ${labelFor(m.id)} —`);
      renderChecks();
      break;
    case 'fixLog':
      logFix(m.line);
      break;
    case 'fixDone':
      state.fixing = null;
      logFix(m.ok ? L('✓ Terminé', '✓ Done') : L('✗ Échec', '✗ Failed'));
      renderChecks();
      break;
    case 'models':
      state.models = m;
      renderPopover();
      renderHeader();
      renderMeta();
      break;
    case 'conversations':
      state.convs = m.list || [];
      if (m.running) state.running = new Set(m.running);
      if (state.current) {
        const cur = state.convs.find((c) => c.id === state.current.id);
        if (cur && cur.title !== state.current.title && !titleEl.isContentEditable) {
          state.current.title = cur.title;
          renderHeader();
        }
      }
      renderConvList();
      break;
    case 'conversation':
      state.current = m.conv;
      state.draft = null;
      if (m.running) state.running.add(m.conv.id); else state.running.delete(m.conv.id);
      state.openTools.clear();
      state.groupOpen.clear();
      renderAll();
      if (pendingRename === m.conv.id) { pendingRename = null; startRename(); }
      send({ type: 'refreshUsage', workspace: m.conv.settings && m.conv.settings.workspace || '' });
      break;
    case 'settingsSaved':
      if (state.current && state.current.id === m.convId) state.current.settings = m.settings;
      break;
    case 'runState':
      if (m.running) state.running.add(m.convId); else state.running.delete(m.convId);
      if (!m.running) { delete state.phase[m.convId]; delete state.phaseStart[m.convId]; }
      if (!m.running && state.queued && state.queued.convId === m.convId) {
        const q = state.queued;
        state.queued = null;
        send({ type: 'send', convId: q.convId, text: q.text, settings: q.settings });
      }
      renderConvList();
      renderComposer();
      renderStepper();
      break;
    case 'phase': {
      const prev = state.phase[m.convId];
      if (!prev || prev.phase !== m.phase || prev.label !== m.label) state.phaseStart[m.convId] = Date.now();
      state.phase[m.convId] = { phase: m.phase, label: m.label, round: m.round || 0, agent: m.agent || '' };
      renderStepper();
      break;
    }
    case 'msgAdd':
      if (isCurrent(m.convId)) { state.current.messages.push(m.msg); appendMessage(m.msg); }
      if (m.msg.from === 'system' && isCurrent(m.convId)) announce(m.msg.parts.map((p) => p.text).join(''));
      break;
    case 'msgText': {
      const msg = findMsg(m.convId, m.msgId);
      if (!msg) break;
      const last = msg.parts[msg.parts.length - 1];
      if (last && last.t === 'text') last.text += m.text; else msg.parts.push({ t: 'text', text: m.text });
      scheduleRender(msg);
      break;
    }
    case 'msgTool': {
      const msg = findMsg(m.convId, m.msgId);
      if (!msg) break;
      msg.parts.push(m.tool);
      scheduleRender(msg);
      break;
    }
    case 'msgToolEnd': {
      const msg = findMsg(m.convId, m.msgId);
      if (!msg) break;
      const t = [...msg.parts].reverse().find((p) => p.t === 'tool' && p.id === m.toolId);
      if (t) { t.status = m.ok ? 'ok' : 'error'; t.output = m.output; }
      scheduleRender(msg);
      break;
    }
    case 'msgStatus':
      state.status[m.msgId] = m.status;
      { const msg = findMsg(m.convId, m.msgId); if (msg) scheduleRender(msg); }
      break;
    case 'msgEnd': {
      if (!isCurrent(m.convId)) break;
      const i = state.current.messages.findIndex((x) => x.id === m.msg.id);
      if (i >= 0) state.current.messages[i] = m.msg;
      delete state.status[m.msg.id];
      scheduleRender(m.msg);
      {
        const txt = [...m.msg.parts].reverse().find((p) => p.t === 'text');
        const mk = txt && extractMarker(txt.text).marker;
        const said = markerText(mk);
        if (said) announce(`${AGENTS[m.msg.from] || ''} : ${said}`);
      }
      break;
    }
    case 'folderPicked':
      saveSettings({ workspace: m.path });
      send({ type: 'refreshUsage', workspace: m.path });
      break;
    case 'filesPicked':
      for (const p of m.paths || []) if (!state.attachments.includes(p)) state.attachments.push(p);
      renderAttachments();
      updateSendState();
      $('#input').focus();
      break;
    case 'limits':
      state.limits = m.limits || {};
      renderMeta();
      if (!$('#usagePop').hidden) renderUsagePop();
      break;
    case 'commands':
      state.commands = { claude: m.commands.claude || state.commands.claude, codex: m.commands.codex || state.commands.codex };
      if (!$('#slashMenu').hidden) renderSlash();
      break;
    case 'context':
      if (isCurrent(m.convId)) {
        state.current.context = { ...(state.current.context || {}), [m.agent]: { used: m.used, window: m.window } };
        renderMeta();
      }
      break;
    case 'voiceStatus':
      state.voice.installed = !!(m.status && m.status.installed);
      if (state.voice.installed) state.voice.progress = null;
      if (m.failed) toast(L('Le téléchargement du modèle de dictée a échoué. Il sera retenté au prochain lancement.', 'The dictation model download failed. It will be retried at next launch.'));
      renderMic();
      break;
    case 'voiceInstall':
      state.voice.progress = m.progress;
      renderMic();
      break;
    case 'voiceState': voiceState(m); break;
    case 'voiceLevel': voiceLevel(m.level); break;
    case 'voiceText': voiceText(m.text, m.pending); break;
    case 'voiceFinal': voiceText(m.text, 0, true); break;
    case 'toast':
      toast(m.text);
      break;
  }
}

const isCurrent = (id) => state.current && state.current.id === id;
function findMsg(convId, msgId) {
  if (!isCurrent(convId)) return null;
  return state.current.messages.find((x) => x.id === msgId) || null;
}

// ------------------------------------------------------------------ markdown
function inline(src) {
  const slots = [];
  const keep = (html) => `\u0000${slots.push(html) - 1}\u0000`;
  let s = String(src).replace(/`([^`\n]+)`/g, (_, c) => keep(`<code>${esc(c)}</code>`));
  s = s.replace(/\[([^\]\n]+)\]\((https?:\/\/[^\s)]+)\)/g, (_, t, u) => keep(`<a data-href="${esc(u)}" title="${esc(u)}">${esc(t)}</a>`));
  s = s.replace(/https?:\/\/[^\s<>()"'`]+[^\s<>()"'`.,;:!?]/g, (u) => keep(`<a data-href="${esc(u)}">${esc(u)}</a>`));
  s = esc(s);
  s = s.replace(/\*\*([^*\n]+)\*\*/g, '<strong>$1</strong>');
  s = s.replace(/(^|[^*\w])\*([^*\n]+)\*(?!\w)/g, '$1<em>$2</em>');
  s = s.replace(/~~([^~\n]+)~~/g, '<del>$1</del>');
  return s.replace(/\u0000(\d+)\u0000/g, (_, i) => slots[+i]);
}

function markdown(text) {
  const lines = String(text).replace(/\r/g, '').split('\n');
  // Le plus haut titre du message devient un h2 (le h1 est le titre de la conversation).
  let fenced = false, top = 6;
  for (const l of lines) {
    if (/^\s*(```|~~~)/.test(l)) fenced = !fenced;
    else if (!fenced) { const t = /^(#{1,6})\s+/.exec(l); if (t) top = Math.min(top, t[1].length); }
  }
  let html = '';
  let para = [];
  const flush = () => { if (para.length) { html += `<p>${para.map(inline).join('<br>')}</p>`; para = []; } };
  const listRe = /^(\s*)([-*+]|\d+[.)])\s+(.*)$/;
  const tableSep = /^\s*\|?\s*:?-{2,}:?\s*(\|\s*:?-{2,}:?\s*)*\|?\s*$/;

  for (let i = 0; i < lines.length; i++) {
    const line = lines[i];
    const fence = line.match(/^\s*(```+|~~~+)\s*([\w+#.-]*)/);
    if (fence) {
      flush();
      const code = [];
      i++;
      while (i < lines.length && !lines[i].trim().startsWith(fence[1])) code.push(lines[i++]);
      const lang = fence[2] || L('texte', 'text');
      html += `<div class="codeblock"><div class="codeblock-head"><span>${esc(lang)}</span>` +
        `<button class="icon-btn copy-code" aria-label="${L('Copier le code', 'Copy code')}" title="${L('Copier', 'Copy')}">${icon('copy')}</button></div>` +
        `<pre><code>${esc(code.join('\n'))}</code></pre></div>`;
      continue;
    }
    if (!line.trim()) { flush(); continue; }
    const h = line.match(/^(#{1,6})\s+(.*)$/);
    if (h) { flush(); const n = Math.min(h[1].length - top + 2, 4); html += `<h${n}>${inline(h[2])}</h${n}>`; continue; }
    if (/^\s*([-*_])(\s*\1){2,}\s*$/.test(line)) { flush(); html += '<hr>'; continue; }
    if (/^\s*>/.test(line)) {
      flush();
      const q = [];
      while (i < lines.length && /^\s*>/.test(lines[i])) q.push(lines[i++].replace(/^\s*>\s?/, ''));
      i--;
      html += `<blockquote>${markdown(q.join('\n'))}</blockquote>`;
      continue;
    }
    if (line.includes('|') && i + 1 < lines.length && tableSep.test(lines[i + 1]) && lines[i + 1].includes('-')) {
      flush();
      const cells = (l) => l.trim().replace(/^\|/, '').replace(/\|$/, '').split('|').map((c) => c.trim());
      const head = cells(line);
      i += 2;
      let body = '';
      while (i < lines.length && lines[i].includes('|') && lines[i].trim()) {
        body += `<tr>${cells(lines[i]).map((c) => `<td>${inline(c)}</td>`).join('')}</tr>`;
        i++;
      }
      i--;
      html += `<table><thead><tr>${head.map((c) => `<th>${inline(c)}</th>`).join('')}</tr></thead><tbody>${body}</tbody></table>`;
      continue;
    }
    if (listRe.test(line)) {
      flush();
      const items = [];
      while (i < lines.length) {
        const m = lines[i].match(listRe);
        if (m) {
          const ordered = /\d/.test(m[2]);
          items.push({ indent: m[1].replace(/\t/g, '    ').length, ordered, start: ordered ? parseInt(m[2], 10) : 1, text: m[3] });
          i++;
        } else if (lines[i].trim() && /^\s{2,}/.test(lines[i]) && items.length) {
          items[items.length - 1].text += '\n' + lines[i].trim();
          i++;
        } else break;
      }
      i--;
      html += renderList(items);
      continue;
    }
    para.push(line);
  }
  flush();
  return html;
}

function renderList(items) {
  let html = '';
  const stack = [];
  for (const it of items) {
    while (stack.length && it.indent < stack[stack.length - 1].indent) html += `</li></${stack.pop().tag}>`;
    const top = stack[stack.length - 1];
    if (!top || it.indent > top.indent) {
      const tag = it.ordered ? 'ol' : 'ul';
      stack.push({ indent: it.indent, tag });
      html += `<${tag}${it.ordered && it.start !== 1 ? ` start="${it.start}"` : ''}><li>`;
    } else {
      html += '</li><li>';
    }
    let t = it.text;
    const task = t.match(/^\[( |x|X)\]\s+(.*)$/s);
    if (task) t = (task[1] === ' ' ? '☐ ' : '☑ ') + task[2];
    html += t.split('\n').map(inline).join('<br>');
  }
  while (stack.length) html += `</li></${stack.pop().tag}>`;
  return html;
}

// Retire les lignes « STATUT: … » / « VERDICT: … » et renvoie le dernier marqueur.
function extractMarker(text) {
  let marker = null;
  const re = /^[ \t]*[*_`]*[ \t]*(STATUT|VERDICT)[ \t]*:[ \t]*[*_`]*[ \t]*([A-Za-zÀ-ÿ_ ]+?)[ \t]*[*_`]*[ \t]*$/gim;
  const cleaned = text.replace(re, (_, k, v) => { marker = { key: k.toUpperCase(), value: v.toUpperCase() }; return ''; });
  return { text: cleaned.replace(/\n{3,}/g, '\n\n').trimEnd(), marker };
}

function markerText(mk) {
  if (!mk) return '';
  const v = mk.value.normalize('NFD').replace(/[\u0300-\u036f]/g, '');
  if (v.includes('APPROUV') || v.includes('APPROVED')) return L('travail approuvé', 'work approved');
  if (v.includes('CORRECTION')) return L('corrections demandées', 'changes requested');
  if (v.includes('PLAN')) return L('plan prêt', 'plan ready');
  return '';
}

function markerBadge(mk) {
  if (!mk) return '';
  const v = mk.value.normalize('NFD').replace(/[\u0300-\u036f]/g, '');
  if (v.includes('APPROUV') || v.includes('APPROVED')) return `<span class="badge ok">${icon('check')}${L('Approuvé', 'Approved')}</span>`;
  if (v.includes('CORRECTION')) return `<span class="badge warn">${icon('alert')}${L('Corrections demandées', 'Changes requested')}</span>`;
  if (v.includes('PLAN')) return `<span class="badge ok">${icon('check')}${L('Plan prêt', 'Plan ready')}</span>`;
  if (v.includes('REPONDU')) return `<span class="badge">${icon('check')}${L('Répondu', 'Answered')}</span>`;
  return '';
}

// ------------------------------------------------------------------ rendu des messages
const ROLE_LABEL = { architect: L('Architecte', 'Architect'), developer: L('Développeur', 'Developer') };
function phaseLabel(msg) {
  const r = ROLE_LABEL[msg.role] || '';
  switch (msg.phase) {
    case 'plan': return `${r} · Plan`;
    case 'code': return `${r} · Code`;
    case 'review': return `${r} · ${L('Revue', 'Review')} ${msg.round}`;
    case 'fix': return `${r} · ${L('Corrections', 'Fixes')} ${msg.round}`;
    case 'direct': return `${r} · Direct`;
    default: return r;
  }
}

const TOOL_ICON = {
  Commande: 'terminal', Lecture: 'file', Création: 'file', Modification: 'edit', Recherche: 'search',
  Fichiers: 'search', 'Page web': 'globe', 'Recherche web': 'globe', Tâches: 'list', 'Sous-agent': 'bot', Outil: 'bot',
};

const msgEls = new Map(); // msgId -> élément

function messageEl(msg) {
  if (msg.from === 'user') {
    const w = el('div', 'msg msg-user');
    const b = el('div', 'bubble');
    b.textContent = msg.parts.map((p) => p.text || '').join('');
    w.appendChild(b);
    return w;
  }
  if (msg.from === 'system') {
    const w = el('div', `msg msg-system ${msg.tone || ''}`);
    const ic = msg.tone === 'success' ? 'check' : msg.tone === 'info' ? 'spark' : 'alert';
    w.innerHTML = `<span class="pill">${icon(ic)}<span>${esc(msg.parts.map((p) => p.text).join(''))}</span></span>${systemActions(msg)}`;
    return w;
  }
  const w = el('div', `msg msg-agent ${msg.from}`);
  w.dataset.id = msg.id;
  fillAgent(w, msg);
  return w;
}

// Rendu incrémental : la structure du message est créée une fois ; seuls les
// blocs dont le HTML a changé sont réécrits. La ligne d'état est persistante,
// pour que spinner et scintillement ne redémarrent pas à chaque image du flux.
function agentShell(w, msg) {
  if (w._shell) return w._shell;
  w.innerHTML =
    `<div class="avatar ${msg.from}" aria-hidden="true">${AGENTS[msg.from] ? brand(msg.from) : icon('bot')}</div>` +
    `<div class="msg-head"></div>` +
    `<div class="msg-body"><div class="msg-parts"></div>` +
    `<div class="msg-status" hidden><span class="spinner" aria-hidden="true"></span><span class="shimmer"></span></div>` +
    `<div class="msg-tail"></div></div>`;
  w._shell = {
    head: w.querySelector('.msg-head'), parts: w.querySelector('.msg-parts'),
    status: w.querySelector('.msg-status'), statusText: w.querySelector('.msg-status .shimmer'),
    tail: w.querySelector('.msg-tail'), segs: new Map(),
  };
  return w._shell;
}

const setHtml = (node, html) => { if (node._html !== html) { node.innerHTML = html; node._html = html; } };

function fillAgent(w, msg) {
  const sh = agentShell(w, msg);
  const streaming = !!msg.streaming;
  w.classList.toggle('streaming', streaming);
  thinkingOrb(w, msg.from, streaming);

  // Marqueur (STATUT/VERDICT) : seulement sur le dernier texte.
  let marker = null;
  const parts = msg.parts.map((p) => ({ ...p }));
  for (let i = parts.length - 1; i >= 0; i--) {
    if (parts[i].t === 'text') { const r = extractMarker(parts[i].text); parts[i].text = r.text; marker = r.marker; break; }
  }

  // Segments : un bloc de texte, ou un groupe d'outils consécutifs.
  const segs = [];
  let group = [];
  const flushGroup = (isLast) => {
    if (!group.length) return;
    const key = `${msg.id}:${group[0].id}`;
    const running = group.some((t) => t.status === 'running');
    const open = state.groupOpen.has(key) ? state.groupOpen.get(key) : (streaming && isLast);
    const n = group.length;
    const fails = group.filter((t) => t.status === 'error').length;
    const edits = group.filter((t) => t.name === 'Modification' || t.name === 'Création').length;
    let summary = plural(n, 'action', 'actions');
    if (edits) summary += ` · ${plural(edits, L('modif', 'edit'), L('modifs', 'edits'))}`;
    if (fails) summary += ` · <span class="tools-fail">${icon('x')}${plural(fails, L('échec', 'failure'), L('échecs', 'failures'))}</span>`;
    const lastTool = group[n - 1];
    const live = running ? `<span class="tool-detail">${esc(toolName(lastTool.name))}${L(' : ', ': ')}${esc(firstLine(lastTool.detail))}</span>` : '';
    segs.push({ key: 'g:' + key, html:
      `<div class="tools${open ? ' open' : ''}" data-key="${esc(key)}">` +
      `<button class="tools-head" aria-expanded="${open}">${icon('chevron', 'chev')}` +
      `${running ? '<span class="spinner" aria-hidden="true"></span>' : ''}<span>${summary}</span>${live}</button>` +
      `<div class="tools-body"><div class="tools-inner">${group.map(toolHtml).join('')}</div></div></div>` });
    group = [];
  };
  parts.forEach((p, i) => {
    if (p.t === 'tool') { group.push(p); return; }
    flushGroup(false);
    if (p.text && p.text.trim()) segs.push({ key: 't:' + i, html: `<div class="md">${markdown(p.text)}</div>` });
  });
  flushGroup(true);

  // Réconciliation par clé.
  const keep = new Set();
  segs.forEach((seg, i) => {
    let node = sh.segs.get(seg.key);
    if (!node) { node = el('div', 'seg'); sh.segs.set(seg.key, node); }
    keep.add(seg.key);
    setHtml(node, seg.html);
    if (sh.parts.children[i] !== node) sh.parts.insertBefore(node, sh.parts.children[i] || null);
  });
  for (const [k, node] of sh.segs) if (!keep.has(k)) { node.remove(); sh.segs.delete(k); }

  setHtml(sh.head,
    `<span class="msg-name ${msg.from}">${AGENTS[msg.from] || msg.from}</span>` +
    `<span class="badge">${esc(phaseLabel(msg))}</span>${markerBadge(marker)}` +
    `${msg.model ? `<span class="msg-model" data-tip="${esc(msg.model)}">${esc(modelName(msg.from, msg.model))}</span>` : ''}`);

  sh.status.hidden = !streaming;
  const st = state.status[msg.id] || L('Démarrage…', 'Starting…');
  if (sh.statusText.textContent !== st) sh.statusText.textContent = st;

  let tail = '';
  if (msg.error && !streaming) {
    const he = humanError(msg.error, msg.from);
    tail += `<div class="msg-error">${icon('alert')}<div class="err-body"><span>${esc(he.text)}</span>` +
      (he.raw ? `<details class="err-raw"><summary>${L('Détails', 'Details')}</summary><pre>${esc(he.raw)}</pre></details>` : '') +
      `</div><button type="button" class="btn btn-secondary err-retry">${L('Réessayer', 'Retry')}</button></div>`;
  }
  if (!streaming && msg.ended && msg.ts) {
    const dur = fmtDur(msg.ended - msg.ts);
    const out = msg.usage && msg.usage.output_tokens;
    const tok = out != null ? ` · ${fmtNum(out)} ${out > 1 ? L('jetons générés', 'tokens generated') : L('jeton généré', 'token generated')}` : '';
    tail += `<div class="msg-foot"><span>${dur}${tok}</span>` +
      `<button class="icon-btn msg-copy" aria-label="${L('Copier la réponse', 'Copy answer')}" title="${L('Copier la réponse', 'Copy answer')}">${icon('copy')}</button></div>`;
  }
  const arrive = w._streamed && !streaming && tail && !sh.tail._html;
  if (streaming) w._streamed = true;
  setHtml(sh.tail, tail);
  if (arrive) sh.tail.classList.add('arrive');
}

// Erreurs connues en français ; le texte brut reste sous « Détails ».
function humanError(raw, agent) {
  const s = String(raw || ''), who = AGENTS[agent] || L('L\'agent', 'The agent');
  const rules = [
    [/overload|\b529\b|surcharg/i, L(`Les serveurs de ${who} sont surchargés. Réessayez dans un instant.`, `${who}'s servers are overloaded. Try again in a moment.`)],
    [/rate.?limit|\b429\b|usage limit|limit reached|quota/i, L(`Limite d'utilisation de ${who} atteinte. Attendez sa réinitialisation ou changez de modèle.`, `${who} usage limit reached. Wait for it to reset or switch models.`)],
    [/\b401\b|unauthori[sz]ed|not logged in|authentication|invalid.*(token|credential)/i, L(`${who} n'est plus connecté. Reconnectez-le depuis la vérification (bas de la barre latérale).`, `${who} is no longer signed in. Sign in again from the setup check (bottom of the sidebar).`)],
    [/ENOTFOUND|ECONNRESET|ECONNREFUSED|ETIMEDOUT|network error|socket hang up/i, L(`Connexion à ${who} impossible. Vérifiez votre connexion Internet.`, `Could not reach ${who}. Check your Internet connection.`)],
    [/prompt is too long|context.{0,20}(length|window|limit)|maximum context/i, L(`La conversation dépasse la mémoire de ${who}. Lancez /compact ou ouvrez une nouvelle conversation.`, `The conversation is larger than ${who}'s memory. Run /compact or start a new conversation.`)],
  ];
  for (const [re, text] of rules) if (re.test(s)) return { text, raw: s };
  return s.length > 180 ? { text: L(`${who} a rencontré une erreur.`, `${who} ran into an error.`), raw: s } : { text: s, raw: '' };
}
const fmtDur = (ms) => {
  const secs = Math.max(1, Math.round(ms / 1000));
  return secs >= 60 ? `${Math.floor(secs / 60)} min ${secs % 60} s` : `${secs} s`;
};
// Nom lisible d'un modèle (« opus » → « Opus 5.5 ») ; l'identifiant brut reste dans l'infobulle.
function modelName(agent, id) {
  if (!id) return '';
  const list = modelList(agent);
  const low = String(id).toLowerCase();
  const hit = list.find((m) => m.id === id) || list.find((m) => low.includes(m.id.toLowerCase()));
  return hit ? hit.label : id;
}

// Actions proposées sous une pastille système (fin de travail, limite de cycles, arrêt).
function runFiles(msgId) {
  const msgs = state.current ? state.current.messages : [];
  let end = msgs.findIndex((x) => x.id === msgId);
  if (end < 0) end = msgs.length;
  let start = end - 1;
  while (start >= 0 && msgs[start].from !== 'user') start--;
  const files = new Set();
  for (const m of msgs.slice(start + 1, end)) for (const p of m.parts || []) {
    if (p.t !== 'tool' || !/^(Modification|Création)$/.test(p.name)) continue;
    for (const line of String(p.detail || '').split('\n')) {
      const f = line.replace(/^\s*[+~-]\s*/, '').trim();
      if (f) files.add(f);
    }
  }
  return [...files];
}
function systemActions(msg) {
  const t = msg.parts.map((p) => p.text).join('');
  // kind : envoyé par le moteur ; le texte n'est relu que pour les anciennes conversations.
  const kind = msg.kind || (/cycles de revue atteinte/.test(t) ? 'limit' : /^Arrêté à votre demande/.test(t) ? 'stopped' : '');
  if (kind === 'limit') {
    return `<div class="sys-actions"><button type="button" class="link-btn" data-act="continue">${L('Continuer les corrections', 'Continue the fixes')}</button>` +
      `<button type="button" class="link-btn" data-act="rounds">${L('Augmenter la limite', 'Raise the limit')}</button></div>`;
  }
  if (kind === 'stopped') return `<div class="sys-actions"><button type="button" class="link-btn" data-act="resume">${L('Reprendre', 'Resume')}</button></div>`;
  if (msg.tone === 'success') {
    const files = runFiles(msg.id);
    return `<div class="sys-actions">` +
      (files.length ? `<button type="button" class="link-btn" data-act="files" aria-expanded="false">${plural(files.length, L('fichier modifié', 'file changed'), L('fichiers modifiés', 'files changed'))}</button>` : '') +
      `<button type="button" class="link-btn" data-act="open">${L('Ouvrir le dossier', 'Open folder')}</button></div>` +
      (files.length ? `<ul class="run-files" hidden>${files.map((f) => `<li>${esc(f)}</li>`).join('')}</ul>` : '');
  }
  return '';
}

const pluralRules = new Intl.PluralRules(LOCALE);
const plural = (n, one, many) => `${fmtNum(n)} ${pluralRules.select(n) === 'one' ? one : many}`;

const firstLine = (s) => String(s || '').split('\n')[0];
const fmtNum = (n) => Number(n).toLocaleString(LOCALE);

function toolHtml(t) {
  const open = state.openTools.has(t.id);
  const st = t.status === 'running' ? '<span class="spinner" aria-hidden="true"></span>'
    : t.status === 'error' ? icon('x') : icon('check');
  const hasOut = (t.output && t.output.trim()) || (t.detail && t.detail.includes('\n'));
  const out = [t.detail && t.detail.includes('\n') ? t.detail : '', t.output || ''].filter(Boolean).join('\n\n');
  return `<div class="tool${open ? ' open' : ''}" data-tool="${esc(t.id)}">` +
    `<button class="tool-row" ${hasOut ? `aria-expanded="${open}"` : 'tabindex="-1"'}>` +
    `${icon(TOOL_ICON[t.name] || 'bot')}<span class="tool-name">${esc(toolName(t.name))}</span>` +
    `<span class="tool-detail" title="${esc(t.detail)}">${esc(firstLine(t.detail))}</span>` +
    `<span class="tool-state ${t.status}">${st}</span></button>` +
    (hasOut ? `<div class="tool-out-wrap"><div><pre class="tool-out">${esc(out)}</pre></div></div>` : '') + '</div>';
}

// Rendu groupé par frame pendant le flux.
const dirty = new Map();
let rafPending = false;
function scheduleRender(msg) {
  dirty.set(msg.id, msg);
  if (rafPending) return;
  rafPending = true;
  requestAnimationFrame(() => {
    rafPending = false;
    const stick = nearBottom();
    for (const m of dirty.values()) {
      const w = msgEls.get(m.id);
      if (w) fillAgent(w, m);
    }
    dirty.clear();
    if (stick) scrollToBottom();
  });
}

const threadEl = $('#thread');
threadEl.addEventListener('scroll', () => $('.main').classList.toggle('scrolled', threadEl.scrollTop > 4), { passive: true });
new ResizeObserver(([e]) => {
  const stick = nearBottom();
  $('.main').style.setProperty('--composer-h', `${Math.ceil(e.target.offsetHeight)}px`);
  if (stick) scrollToBottom();
}).observe($('.composer-wrap'));
const nearBottom = () => threadEl.scrollHeight - threadEl.scrollTop - threadEl.clientHeight < 120;
const scrollToBottom = () => { threadEl.scrollTop = threadEl.scrollHeight; };

function appendMessage(msg) {
  const inner = $('#threadInner');
  const stick = nearBottom() || msg.from === 'user';
  const w = messageEl(msg);
  w.classList.add('enter');
  msgEls.set(msg.id, w);
  inner.appendChild(w);
  if (stick) scrollToBottom();
  renderOrbStage();
}

function renderThread() {
  const inner = $('#threadInner');
  for (const w of msgEls.values()) if (w._orb) { w._orb.destroy(); w._orb = null; }
  inner.innerHTML = '';
  msgEls.clear();
  inner.classList.remove('swap');
  void inner.offsetWidth;
  inner.classList.add('swap');
  const msgs = state.current ? state.current.messages : [];
  for (const m of msgs) {
    const w = messageEl(m);
    msgEls.set(m.id, w);
    inner.appendChild(w);
  }
  scrollToBottom();
  renderOrbStage();
}

// ------------------------------------------------------------------ autres zones
function renderAll() {
  renderEmpty();
  renderMeta();
  renderAttachments();
  renderConvList();
  renderHeader();
  renderStepper();
  renderThread();
  renderComposer();
  renderPopover();
}

function dayGroup(ts) {
  const d = new Date(ts), now = new Date();
  const start = new Date(now.getFullYear(), now.getMonth(), now.getDate()).getTime();
  if (ts >= start) return L("Aujourd'hui", 'Today');
  if (ts >= start - 864e5) return L('Hier', 'Yesterday');
  if (ts >= start - 7 * 864e5) return L('7 derniers jours', 'Previous 7 days');
  return d.toLocaleDateString(LOCALE, { month: 'long', year: 'numeric' });
}

function folderName(p) {
  if (!p) return '';
  const parts = p.replace(/[\\/]+$/, '').split(/[\\/]/);
  return parts[parts.length - 1] || p;
}

let convListShown = false;
function renderConvList() {
  const list = $('#convList');
  const before = convListShown ? rectsOf(list) : null;
  list.innerHTML = '';
  // Stagger : seulement au tout premier affichage (rare), jamais en filtrant.
  list.classList.toggle('intro', !convListShown && state.convs.length > 0);
  if (state.convs.length) convListShown = true;
  if (!state.convs.length) { list.appendChild(el('div', 'conv-empty', L('Aucune conversation', 'No conversations yet'))); return; }
  const q = $('#convSearch').value.trim().toLowerCase();
  const live = state.convs.filter((c) => !pendingDelete.has(c.id));
  const convs = q ? live.filter((c) => (c.title + ' ' + (c.workspace || '')).toLowerCase().includes(q)) : live;
  if (!convs.length) {
    const none = el('div', 'conv-empty', L(`Aucune conversation pour « ${esc($('#convSearch').value.trim())} »`, `No conversations match “${esc($('#convSearch').value.trim())}”`));
    const clear = el('button', 'link-btn', L('Effacer la recherche', 'Clear search'));
    clear.type = 'button';
    clear.addEventListener('click', () => { $('#convSearch').value = ''; renderConvList(); $('#convSearch').focus(); });
    none.appendChild(document.createElement('br'));
    none.appendChild(clear);
    list.appendChild(none);
    return;
  }
  let lastGroup = '';
  for (const c of convs) {
    const g = dayGroup(c.updated);
    if (g !== lastGroup) { list.appendChild(el('div', 'conv-group', esc(g))); lastGroup = g; }
    const active = !!(state.current && state.current.id === c.id);
    const item = el('div', `conv-item${active ? ' active' : ''}`);
    item.dataset.id = c.id;
    // Une ligne = un vrai bouton ; renommer et supprimer sont des boutons voisins (pas imbriqués).
    item.innerHTML =
      `<button type="button" class="conv-open"${active ? ' aria-current="page"' : ''}${c.title.length > 30 ? ` data-tip="${esc(c.title)}"` : ''}>` +
      (state.running.has(c.id) ? `<span class="conv-running"><span class="sr-only">${L('En cours :', 'Running:')}</span></span>` : '') +
      `<span class="conv-text"><span class="conv-name">${esc(c.title)}</span>` +
      `<span class="conv-sub">${esc(folderName(c.workspace) || L('Aucun dossier', 'No folder'))}</span></span></button>` +
      `<span class="conv-tools">` +
      `<button type="button" class="icon-btn conv-ren" aria-label="${L(`Renommer « ${esc(c.title)} »`, `Rename “${esc(c.title)}”`)}" data-tip="${L('Renommer', 'Rename')}">${icon('edit')}</button>` +
      `<button type="button" class="icon-btn conv-del" aria-label="${L(`Supprimer « ${esc(c.title)} »`, `Delete “${esc(c.title)}”`)}" data-tip="${L('Supprimer', 'Delete')}">${icon('trash')}</button></span>`;
    list.appendChild(item);
  }
  // 10 · Tri animé : une conversation qui remonte en tête glisse jusqu'à sa nouvelle place
  // (pas pendant une recherche : on filtre à chaque frappe).
  if (!q && !list.classList.contains('intro')) flipFrom(list, before);
}

function renderHeader() {
  const s = settings();
  $('#convTitle').textContent = state.current ? state.current.title : L('Nouvelle conversation', 'New conversation');
  const chip = $('#workspaceChip');
  $('#workspaceLabel').textContent = s.workspace ? folderName(s.workspace) : L('Choisir un dossier', 'Choose a folder');
  chip.dataset.tip = s.workspace ? L(`Les agents travaillent dans :\n${s.workspace}\nCliquez pour changer de dossier`, `The agents work in:\n${s.workspace}\nClick to change folder`) : L('Choisir le dossier du projet', 'Choose the project folder');
  chip.classList.toggle('missing', !s.workspace);
  const arch = s.planner, dev = other(arch);
  const modelLabel = (agent) => {
    const id = s[agent + 'Model'];
    if (!id) return '';
    const list = state.models ? state.models[agent] : [];
    const m = (list || []).find((x) => x.id === id);
    return m ? m.label : id;
  };
  const seg = (agent, role) => {
    const ml = modelLabel(agent);
    return `${brand(agent)}${AGENTS[agent]}<small>${role}${ml ? `<span class="model"> · ${esc(ml)}</span>` : ''}</small>`;
  };
  const a = $('#duoArch'), d = $('#duoDev');
  const ml = (x) => (modelLabel(x) ? ' (' + modelLabel(x) + ')' : '');
  $('#duoPill').dataset.tip = L(`Architecte : ${AGENTS[arch]}${ml(arch)}\nDéveloppeur : ${AGENTS[dev]}${ml(dev)}\nCliquez pour inverser les rôles ou régler les cycles de revue`,
    `Architect: ${AGENTS[arch]}${ml(arch)}\nDeveloper: ${AGENTS[dev]}${ml(dev)}\nClick to swap roles or set the review cycles`);
  $('#duoPill').setAttribute('aria-label', L(`Rôles et revue : ${AGENTS[arch]} planifie et relit, ${AGENTS[dev]} écrit le code`, `Roles and review: ${AGENTS[arch]} plans and reviews, ${AGENTS[dev]} writes the code`));
  a.className = `duo-seg ${arch}`; a.innerHTML = seg(arch, L('plan et revue', 'plan and review'));
  d.className = `duo-seg ${dev}`; d.innerHTML = seg(dev, 'code');
}

function renderStepper() {
  const id = state.current && state.current.id;
  const ph = id && state.phase[id];
  const running = id && state.running.has(id);
  const st = $('#stepper');
  const show = running && ph && ph.phase !== 'idle';
  $('.main').style.setProperty('--stepper-h', show ? '40px' : '0px');
  $('.main').classList.toggle('has-stepper', !!show);
  if (!show) { st.hidden = true; st._wasHidden = true; st._cur = null; return; }
  st.hidden = false;
  const order = { plan: 0, code: 1, fix: 1, review: 2, direct: -1 };
  const cur = order[ph.phase] ?? -1;
  st.querySelector('ol').hidden = cur < 0;
  // La boucle se voit : « Corrections » à la place de « Code », et le numéro de revue sur la limite.
  const round = ph.round || +((/(?:revue|review) (\d+)/i.exec(ph.label || '') || [])[1] || 0);
  st.querySelector('li[data-step="code"] .step-t').textContent = ph.phase === 'fix' ? L('Corrections', 'Fixes') : 'Code';
  st.querySelector('li[data-step="review"] .step-t').textContent = round ? `${L('Revue', 'Review')} ${round}/${settings().maxRounds}` : L('Revue', 'Review');
  tickElapsed();
  st.querySelectorAll('li').forEach((li, i) => {
    li.classList.toggle('active', i === cur);
    li.classList.toggle('done', cur >= 0 && i < cur);
  });
  const ol = st.querySelector('ol'), ind = st.querySelector('.step-ind'), act = st.querySelector('li.active');
  if (ind && act) {
    const first = ind.hidden || st._wasHidden;
    if (first) ind.style.transition = 'none';
    ind.hidden = false;
    ind.style.width = `${act.offsetWidth}px`;
    ind.style.transform = `translateX(${act.offsetLeft}px)`;
    if (first) { ind.getBoundingClientRect(); ind.style.transition = ''; }
  } else if (ind) ind.hidden = true;
  const label = $('#stepperLabel'), text = ph.label || '';
  if (label.textContent !== text) {
    const dir = st._cur == null || cur === st._cur ? 0 : (cur > st._cur ? 1 : -1);
    label.textContent = text;
    if (dir && !calm()) label.animate([{ transform: `translateX(${12 * dir}px)`, opacity: 0 }, { transform: 'none', opacity: 1 }], { duration: 260, easing: 'cubic-bezier(0.22, 1, 0.36, 1)' });
  }
  st._cur = cur; st._wasHidden = false;
}

function envReady() { return state.checks && state.checks.ready; }

function renderComposer() {
  const running = state.current && state.running.has(state.current.id);
  const stop = $('#stopBtn');
  if (stop.hidden === running) { stop.hidden = !running; if (running) morphIn(stop); }
  $('#input').placeholder = running ? L('Les agents travaillent… Entrée met votre message en file', 'The agents are working… Enter queues your message') : L('Décrivez une tâche ou posez une question.', 'Describe a task or ask a question.');
  const ready = envReady();
  const banner = $('#envBanner');
  banner.hidden = ready || state.checking;
  if (!ready && state.checks) {
    const bad = state.checks.items.filter((i) => i.status === 'error').map((i) => i.label);
    $('#envBannerText').textContent = bad.length ? L(`À corriger : ${bad.join(', ')}`, `To fix: ${bad.join(', ')}`) : L('Configuration incomplète', 'Setup incomplete');
  }
  updateSendState();
}

function updateSendState() {
  const text = $('#input').value.trim();
  const running = state.current && state.running.has(state.current.id);
  $('#sendBtn').hidden = !!running || (!text && !state.attachments.length);
  $('#sendBtn').disabled = (!text && !state.attachments.length) || !envReady();
}

function renderEnv() {
  const c = state.checks;
  const set = (id, item, plan) => {
    const e = $(id);
    if (!item) { e.textContent = '…'; e.className = 'env-val'; return; }
    const ok = item.status === 'ok';
    e.textContent = ok ? (plan ? cap(plan) : 'OK') : (item.status === 'warn' ? L('À vérifier', 'Check') : L('Problème', 'Problem'));
    e.className = `env-val ${ok ? 'ok' : 'bad'}`;
  };
  const find = (id) => c && c.items.find((i) => i.id === id);
  const worst = (a, b) => (!a || !b ? a || b : a.status === 'error' ? a : b.status === 'error' ? b : a.status === 'warn' ? a : b);
  set('#envClaude', worst(find('claude'), find('claude_auth')), c && c.claude && c.claude.plan);
  set('#envCodex', worst(find('codex'), find('codex_auth')), c && c.codex && c.codex.plan);
  renderComposer();
}
const cap = (s) => (s ? s[0].toUpperCase() + s.slice(1) : s);

// ------------------------------------------------------------------ vérification
const CHECK_BRAND = { claude: 'claude', claude_auth: 'claude', codex: 'codex', codex_auth: 'codex' };
const FIX_ORDER = ['node', 'claude', 'codex', 'claude_auth', 'codex_auth'];
function labelFor(id) {
  const it = state.checks && state.checks.items.find((i) => i.id === id);
  return it ? it.label : id;
}

function openChecks() {
  const ov = $('#checkOverlay');
  const was = isOpen(ov);
  reveal(ov);
  renderChecks();
  if (!was) {
    hideTip();
    const f = [$('#fixAll'), $('#checkContinue'), $('#recheck')].find((b) => !b.hidden && !b.disabled);
    (f || $('#checkOverlay .sheet')).focus({ preventScroll: true });
  }
}
function closeChecks() { leave($('#checkOverlay'), 150); $('#input').focus(); }

function renderChecks() {
  const list = $('#checkList');
  const c = state.checks;
  const placeholders = [
    { id: 'node', label: 'Node.js' }, { id: 'claude', label: 'Claude Code' }, { id: 'claude_auth', label: L('Compte Claude', 'Claude account') },
    { id: 'codex', label: 'Codex CLI' }, { id: 'codex_auth', label: L('Compte ChatGPT', 'ChatGPT account') },
  ];
  const items = c ? [...c.items].sort((a, b) => FIX_ORDER.indexOf(a.id) - FIX_ORDER.indexOf(b.id)) : placeholders;
  list.innerHTML = '';
  for (const it of items) {
    const pending = state.checking && !c || state.fixing === it.id;
    const status = pending ? 'pending' : it.status;
    const li = el('li', `check ${status}`);
    const ic = pending ? '<span class="spinner"></span>' : it.status === 'ok' ? icon('check') : it.status === 'warn' ? icon('alert') : icon('x');
    li.innerHTML =
      `<span class="check-icon">${ic}</span>` +
      `<span><span class="check-label">${CHECK_BRAND[it.id] ? brand(CHECK_BRAND[it.id]) : ''}${esc(it.label)}</span><br><span class="check-detail">${esc(pending ? (state.fixing === it.id ? L('En cours…', 'In progress…') : L('Vérification…', 'Checking…')) : it.detail)}</span></span>` +
      (it.fix && !pending && it.status !== 'ok'
        ? `<button class="btn btn-secondary" data-fix="${esc(it.id)}" ${state.fixing ? 'disabled' : ''}>${esc(it.fix.label)}</button>` : '<span></span>');
    list.appendChild(li);
  }
  const ready = c && c.ready;
  const fixable = c ? c.items.filter((i) => i.fix && i.status !== 'ok').map((i) => i.id) : [];
  const auto = state.autoFixing || !!state.fixing;
  $('#fixAll').hidden = !fixable.length || auto;
  $('#fixAll').disabled = !!state.fixing;
  $('#recheck').disabled = !!state.fixing || state.checking;
  const cont = $('#checkContinue');
  cont.disabled = !c || !!state.fixing;
  cont.textContent = ready ? L('Continuer', 'Continue') : L('Plus tard', 'Later');
  cont.className = `btn ${ready ? 'btn-primary' : 'btn-ghost'}`;
  $('#checkTitle').textContent = ready ? L('Tout est prêt', 'All set') : auto ? L('Installation en cours', 'Installing') : c ? L('Configuration requise', 'Setup required') : L('Préparation de Clodex', 'Getting Clodex ready');
  $('#checkSubtitle').textContent = ready
    ? L('Claude Code et Codex sont installés et connectés à vos abonnements', 'Claude Code and Codex are installed and signed in to your plans')
    : auto ? L(`Installation automatique de ce qui manque${state.fixing ? ' : ' + labelFor(state.fixing) : ''}…`, `Installing what is missing${state.fixing ? ': ' + labelFor(state.fixing) : ''}…`)
    : c ? L('Clodex a besoin de Claude Code et de Codex, connectés à un abonnement Claude Pro (ou plus) et ChatGPT Plus (ou plus)', 'Clodex needs Claude Code and Codex, signed in to a Claude Pro (or higher) and ChatGPT Plus (or higher) plan')
      : L('Vérification de Claude Code, de Codex et de vos abonnements…', 'Checking Claude Code, Codex and your plans…');
}

function logFix(line) {
  const log = $('#fixLog');
  log.hidden = false;
  log.textContent += (log.textContent ? '\n' : '') + line;
  log.scrollTop = log.scrollHeight;
}

// ------------------------------------------------------------------ popover réglages
function renderPopover() {
  const s = settings();
  const arch = s.planner, dev = other(arch);
  $('#roleArchAgent').className = `role-agent ${arch}`;
  $('#roleArchAgent').innerHTML = `${brand(arch)}${AGENTS[arch]}`;
  $('#roleDevAgent').className = `role-agent ${dev}`;
  $('#roleDevAgent').innerHTML = `${brand(dev)}${AGENTS[dev]}`;
  $('#maxRounds').textContent = s.maxRounds;
}

function togglePopover(force) {
  const pop = $('#duoPopover');
  const btn = $('#duoPill');
  const open = force ?? !isOpen(pop);
  if (open) reveal(pop); else leave(pop);
  btn.setAttribute('aria-expanded', String(open));
  if (open) {
    hideTip();
    renderPopover();
    const r = btn.getBoundingClientRect();
    pop.style.top = `${r.bottom + 8}px`;
    pop.style.left = `${Math.max(12, Math.min(r.right - pop.offsetWidth, window.innerWidth - pop.offsetWidth - 12))}px`;
    $('#swapRoles').focus();
  }
}

// ------------------------------------------------------------------ micro-animations (/micro-animation)
function calm() { return matchMedia('(prefers-reduced-motion: reduce)').matches; }
// 03 · Compteur : défile de l'ancienne valeur à la nouvelle ; repart de la valeur affichée si on relance.
function countTo(node, from, to, fmt = (v) => `${v} %`, ms = 600) {
  cancelAnimationFrame(node._raf);
  if (calm() || from == null || from === to) { node.textContent = fmt(to); return; }
  const t0 = performance.now(), ease = (x) => 1 - Math.pow(1 - x, 3);
  const step = (t) => {
    const k = Math.min(1, (t - t0) / ms);
    node.textContent = fmt(Math.round(from + (to - from) * ease(k)));
    if (k < 1) node._raf = requestAnimationFrame(step);
  };
  node.textContent = fmt(from);
  node._raf = requestAnimationFrame(step);
}
// 07 · Icône qui se transforme : la nouvelle icône tourne de -45° jusqu'à sa place.
function morphIn(node) {
  const svg = node && node.querySelector('svg');
  if (!svg || calm()) return;
  svg.animate([{ transform: 'rotate(-45deg) scale(0.6)', opacity: 0 }, { transform: 'none', opacity: 1 }],
    { duration: 300, easing: 'cubic-bezier(0.22, 1, 0.36, 1)' });
}
// 10 · Tri animé (FLIP) : chaque élément glisse de son ancienne place à la nouvelle.
function flipFrom(container, before, ms = 320) {
  if (calm() || !before || !before.size) return;
  for (const k of container.querySelectorAll('[data-id]')) {
    const top = before.get(k.dataset.id);
    if (top == null) continue;
    const dy = top - k.getBoundingClientRect().top;
    if (Math.abs(dy) > 1) k.animate([{ transform: `translateY(${dy}px)` }, { transform: 'none' }], { duration: ms, easing: 'cubic-bezier(0.65, 0, 0.35, 1)' });
  }
}
const rectsOf = (container) => new Map([...container.querySelectorAll('[data-id]')].map((k) => [k.dataset.id, k.getBoundingClientRect().top]));

// 05 · Bouton aimanté : se penche vers la souris, quelques pixels au plus (règle « unslop » du projet).
function magnet(btn, zone, max = 6, pull = 0.25) {
  if (!btn || !zone || !matchMedia('(hover: hover) and (pointer: fine)').matches) return;
  zone.addEventListener('pointermove', (e) => {
    if (calm() || btn.hidden) return;
    const r = btn.getBoundingClientRect(), k = (v) => Math.max(-max, Math.min(max, v * pull));
    btn.style.translate = `${k(e.clientX - (r.left + r.width / 2))}px ${k(e.clientY - (r.top + r.height / 2))}px`;
  });
  zone.addEventListener('pointerleave', () => { btn.style.translate = ''; });
}
// 06 · Projecteur : un halo discret suit la souris sur les panneaux marqués .spot.
document.addEventListener('pointermove', (e) => {
  const spot = e.target.closest && e.target.closest('.spot');
  if (!spot) return;
  const r = spot.getBoundingClientRect();
  spot.style.setProperty('--x', `${e.clientX - r.left}px`);
  spot.style.setProperty('--y', `${e.clientY - r.top}px`);
}, { passive: true });

// ------------------------------------------------------------------ apparition / disparition
// Les panneaux sortent en 120 ms (fondu) ; une réouverture pendant la sortie l'annule.
const isOpen = (node) => !node.hidden && !node.classList.contains('leaving');
function reveal(node) { clearTimeout(node._leaveT); node.classList.remove('leaving'); node.hidden = false; }
function leave(node, ms = 120) {
  if (node.hidden) return;
  clearTimeout(node._leaveT);
  if (calm()) { node.hidden = true; node.classList.remove('leaving'); return; }
  node.classList.add('leaving');
  node._leaveT = setTimeout(() => { node.hidden = true; node.classList.remove('leaving'); }, ms);
}
const isEditable = (n) => !!n && (n.matches('input, textarea') || n.isContentEditable);
function announce(text) {
  const a = $('#announcer');
  a.textContent = '';
  setTimeout(() => { a.textContent = text; }, 60);
}

// ------------------------------------------------------------------ infobulles
// Une seule infobulle stylée, au survol (après 500 ms, instantanée d'un élément à l'autre) et au clavier.
const tipEl = $('#tip');
let tipT = 0, tipFor = null, tipLast = 0;
function showTip(target, instant = false) {
  const text = target.dataset.tip;
  if (!text || !target.isConnected || target.getAttribute('aria-expanded') === 'true') return;
  tipEl.textContent = text;
  reveal(tipEl);
  tipFor = target;
  const r = target.getBoundingClientRect(), w = tipEl.offsetWidth, h = tipEl.offsetHeight;
  let top = r.bottom + 8;
  if (top + h > window.innerHeight - 8) top = r.top - h - 8;
  tipEl.style.left = `${Math.max(8, Math.min(r.left + r.width / 2 - w / 2, window.innerWidth - w - 8))}px`;
  tipEl.style.top = `${Math.max(8, top)}px`;
  tipEl.style.transformOrigin = top < r.top ? 'center bottom' : 'center top';
  tipEl.classList.toggle('instant', instant);
}
function hideTip() {
  clearTimeout(tipT);
  if (!tipEl.hidden) tipLast = Date.now();
  tipEl.hidden = true;
  tipFor = null;
}
document.addEventListener('pointerover', (e) => {
  if (e.pointerType && e.pointerType !== 'mouse') return;
  const t = e.target.closest ? e.target.closest('[data-tip]') : null;
  if (t === tipFor) return;
  const warm = !tipEl.hidden || Date.now() - tipLast < 400;
  hideTip();
  if (t) tipT = setTimeout(() => showTip(t, warm), warm ? 0 : 500);
});
document.addEventListener('focusin', (e) => {
  hideTip();
  const t = e.target.closest ? e.target.closest('[data-tip]') : null;
  if (t && t.matches(':focus-visible')) showTip(t);
});
document.addEventListener('focusout', hideTip);
document.addEventListener('pointerdown', hideTip, true);
threadEl.addEventListener('scroll', hideTip, { passive: true });

// ------------------------------------------------------------------ toast
// S'arrête au survol, au focus et quand la fenêtre perd la main ; Ctrl+Z déclenche « Annuler ».
let toastTimer, toastState = null;
function toast(text, action, ms = 3200) {
  const t = $('#toast');
  const prev = toastState;
  toastState = null;
  if (prev && prev.action && prev.action.expire && prev.action !== action) prev.action.expire();
  reveal(t);
  t.textContent = text;
  if (action) {
    const b = el('button', 'toast-action', esc(action.label));
    b.type = 'button';
    b.addEventListener('click', runToastAction);
    t.appendChild(b);
  }
  toastState = { action, left: ms, start: 0, paused: false };
  placeToast(t);
  armToast();
}
function placeToast(t) {
  const main = $('.main').getBoundingClientRect();
  const tops = [...$('.composer-wrap').children].filter((n) => !n.hidden && n.offsetHeight).map((n) => n.getBoundingClientRect().top);
  t.style.left = `${main.left + main.width / 2}px`;
  t.style.bottom = `${Math.max(16, window.innerHeight - Math.min(...tops, window.innerHeight - 110) + 12)}px`;
}
function armToast() {
  clearTimeout(toastTimer);
  const s = toastState;
  if (!s || s.paused) return;
  s.start = Date.now();
  toastTimer = setTimeout(endToast, s.left);
}
function pauseToast() {
  const s = toastState;
  if (!s || s.paused) return;
  s.paused = true;
  s.left = Math.max(1500, s.left - (Date.now() - s.start));
  clearTimeout(toastTimer);
}
function resumeToast() { const s = toastState; if (s && s.paused) { s.paused = false; armToast(); } }
function endToast() {
  const s = toastState;
  toastState = null;
  clearTimeout(toastTimer);
  leave($('#toast'), 150);
  if (s && s.action && s.action.expire) s.action.expire();
}
function runToastAction() {
  const s = toastState;
  toastState = null;
  clearTimeout(toastTimer);
  leave($('#toast'), 150);
  if (s && s.action) s.action.run();
}
$('#toast').addEventListener('mouseenter', pauseToast);
$('#toast').addEventListener('mouseleave', resumeToast);
$('#toast').addEventListener('focusin', pauseToast);
$('#toast').addEventListener('focusout', resumeToast);
window.addEventListener('blur', pauseToast);
window.addEventListener('focus', resumeToast);

// ------------------------------------------------------------------ interactions
function submit() {
  const input = $('#input');
  let text = input.value.trim();
  if ((!text && !state.attachments.length) || !envReady()) return;
  const busy = !!(state.current && state.running.has(state.current.id));
  if (busy && state.queued) { toast(L('Un message attend déjà la fin du travail en cours', 'A message is already waiting for the current work to finish')); return; }
  const s = settings();
  if (!s.workspace) {
    toast(L('Choisissez d\'abord le dossier du projet', 'First choose the project folder'));
    send({ type: 'pickFolder', current: '' });
    return;
  }
  if (state.attachments.length) {
    text += `${text ? '\n\n' : ''}${L('Fichiers joints :', 'Attached files:')}\n${state.attachments.map((p) => `- ${p}`).join('\n')}`;
    state.attachments = [];
    renderAttachments();
  }
  if (state.voice.state !== 'idle') { send({ type: 'voiceCancel' }); voiceReset(); }
  closeSlash();
  input.value = '';
  autosize();
  updateSendState();
  if (busy) {
    state.queued = { convId: state.current.id, text, settings: s };
    toast(L('Message en file : il partira dès que les agents auront fini', 'Message queued: it will be sent when the agents finish'), {
      label: L('Annuler', 'Undo'), undo: true,
      run: () => { const q = state.queued; state.queued = null; if (q) restoreDraft(q.text); },
    }, 6000);
    return;
  }
  send({ type: 'send', convId: state.current ? state.current.id : '', text, settings: s });
}
function restoreDraft(text) {
  const input = $('#input');
  input.value = text;
  autosize();
  updateSendState();
  input.focus();
  input.setSelectionRange(input.value.length, input.value.length);
}
// Arrêter : le message en file revient dans la saisie au lieu de partir tout seul.
function stopRun() {
  if (!state.current || !state.running.has(state.current.id)) return false;
  send({ type: 'stop', convId: state.current.id });
  if (state.queued && state.queued.convId === state.current.id) { const q = state.queued; state.queued = null; restoreDraft(q.text); }
  return true;
}
// Message de suite envoyé par une action (reprendre, continuer, réessayer).
function sendFollow(text) {
  if (!state.current) return;
  if (state.running.has(state.current.id)) { toast(L('Attendez la fin du travail en cours', 'Wait for the current work to finish')); return; }
  if (!envReady()) { openChecks(); return; }
  send({ type: 'send', convId: state.current.id, text, settings: settings() });
}

function autosize() {
  const t = $('#input');
  t.style.height = 'auto';
  t.style.height = `${Math.min(t.scrollHeight, 260)}px`;
}

$('#composer').addEventListener('submit', (e) => { e.preventDefault(); submit(); });
$('#input').addEventListener('input', () => { autosize(); updateSendState(); updateSlash(); });
$('#input').addEventListener('keydown', (e) => {
  if (slashKey(e)) return;
  if (e.key !== 'Enter' || e.shiftKey || e.ctrlKey || e.metaKey || e.altKey) return;
  e.preventDefault();
  if (e.isComposing || e.keyCode === 229 || e.repeat) return;
  submit();
});
$('#stopBtn').addEventListener('click', stopRun);

function newConversation() {
  state.current = null;
  state.draft = { ...(state.defaults || {}), ...(state.draft || {}) };
  $('.app').classList.remove('sidebar-open');
  renderAll();
  $('#input').focus();
}
$('#newConv').addEventListener('click', newConversation);

$('#convList').addEventListener('click', (e) => {
  const item = e.target.closest('.conv-item');
  if (!item) return;
  const id = item.dataset.id;
  if (e.target.closest('.conv-del')) {
    if (state.running.has(id)) { toast(L('Arrêtez d\'abord les agents de cette conversation', 'First stop the agents in this conversation')); return; }
    deleteWithUndo(item, id);
    return;
  }
  if (e.target.closest('.conv-ren')) {
    $('.app').classList.remove('sidebar-open');
    if (isCurrent(id)) startRename(); else { pendingRename = id; send({ type: 'openConversation', id }); }
    return;
  }
  if (!e.target.closest('.conv-open')) return;
  $('.app').classList.remove('sidebar-open');
  send({ type: 'openConversation', id });
});
// 13 · Annulation animée : la ligne glisse et la place se referme ; la vraie suppression n'a lieu
// qu'après 5 s. « Annuler » la fait revenir à sa place d'origine.
const pendingDelete = new Set();
function deleteWithUndo(item, id) {
  const c = state.convs.find((x) => x.id === id);
  const wasCurrent = !!(state.current && state.current.id === id);
  // Une suppression précédente encore en attente devient définitive.
  for (const prev of pendingDelete) { send({ type: 'deleteConversation', id: prev }); pendingDelete.delete(prev); }
  pendingDelete.add(id);
  const done = () => { renderConvList(); if (wasCurrent) newConversation(); };
  if (calm()) done();
  else {
    const h = item.getBoundingClientRect().height;
    item.animate([
      { transform: 'none', opacity: 1, height: `${h}px` },
      { transform: 'translateX(-16px)', opacity: 0, height: `${h}px`, offset: 0.5 },
      { transform: 'translateX(-16px)', opacity: 0, height: '0px', minHeight: '0px', paddingTop: '0px', paddingBottom: '0px' },
    ], { duration: 360, easing: 'cubic-bezier(0.22, 1, 0.36, 1)', fill: 'forwards' }).finished.then(done);
  }
  toast(L(`« ${c ? c.title : 'Conversation'} » supprimée`, `“${c ? c.title : 'Conversation'}” deleted`), {
    label: L('Annuler', 'Undo'), undo: true,
    run: () => {
      pendingDelete.delete(id);
      renderConvList();
      const back = $(`#convList .conv-item[data-id="${CSS.escape(id)}"]`);
      if (back && !calm()) {
        const h = back.getBoundingClientRect().height;
        back.animate([
          { transform: 'translateX(-16px)', opacity: 0, height: '0px', minHeight: '0px', paddingTop: '0px', paddingBottom: '0px' },
          { transform: 'translateX(-16px)', opacity: 0, height: `${h}px`, offset: 0.5 },
          { transform: 'none', opacity: 1, height: `${h}px` },
        ], { duration: 360, easing: 'cubic-bezier(0.22, 1, 0.36, 1)' });
      }
      if (wasCurrent) send({ type: 'openConversation', id });
    },
    expire: () => { if (pendingDelete.delete(id)) send({ type: 'deleteConversation', id }); },
  }, 8000);
}
// Fermeture de la fenêtre pendant l'attente : la suppression demandée est faite.
window.addEventListener('beforeunload', () => { for (const id of pendingDelete) send({ type: 'deleteConversation', id }); });

let pendingRename = null;

$('#workspaceChip').addEventListener('click', () => send({ type: 'pickFolder', current: settings().workspace || '' }));
$('#duoPill').addEventListener('click', (e) => { e.stopPropagation(); togglePopover(); });
$('#swapRoles').addEventListener('click', () => {
  saveSettings({ planner: other(settings().planner) });
  if (calm()) return;
  const ic = $('#swapRoles svg');
  if (ic) ic.animate([{ transform: 'rotate(0deg)' }, { transform: 'rotate(180deg)' }], { duration: 320, easing: 'cubic-bezier(0.77, 0, 0.175, 1)' });
  for (const a of document.querySelectorAll('#duoPopover .role-agent')) {
    a.animate([{ opacity: 0.3, filter: 'blur(2px)', transform: 'translateY(3px)' }, { opacity: 1, filter: 'blur(0)', transform: 'none' }], { duration: 220, easing: 'cubic-bezier(0.23, 1, 0.32, 1)' });
  }
});
$('#roundsMinus').addEventListener('click', () => saveSettings({ maxRounds: Math.max(1, settings().maxRounds - 1) }));
$('#roundsPlus').addEventListener('click', () => saveSettings({ maxRounds: Math.min(10, settings().maxRounds + 1) }));

document.addEventListener('click', (e) => {
  const pop = $('#duoPopover');
  if (isOpen(pop) && !pop.contains(e.target) && !e.target.closest('#duoPill')) togglePopover(false);
});

$('#threadInner').addEventListener('click', (e) => {
  if (e.target.closest('.err-retry')) { sendFollow(L('Reprends là où tu t\'es arrêté : l\'étape précédente a été interrompue par une erreur.', 'Pick up where you left off: the previous step was interrupted by an error.')); return; }
  const act = e.target.closest('[data-act]');
  if (act) {
    const k = act.dataset.act;
    if (k === 'continue') sendFollow(L('Applique les dernières remarques de l\'architecte et termine les corrections.', 'Apply the architect\'s latest notes and finish the fixes.'));
    else if (k === 'resume') sendFollow(L('Reprends là où tu t\'es arrêté.', 'Pick up where you left off.'));
    else if (k === 'rounds') togglePopover(true);
    else if (k === 'open') { const ws = settings().workspace; if (ws) send({ type: 'openPath', path: ws }); }
    else if (k === 'files') {
      const list = act.closest('.msg-system').querySelector('.run-files');
      list.hidden = !list.hidden;
      act.setAttribute('aria-expanded', String(!list.hidden));
    }
    return;
  }
  const a = e.target.closest('a[data-href]');
  if (a) { e.preventDefault(); send({ type: 'openUrl', url: a.dataset.href }); return; }
  const copy = e.target.closest('.copy-code, .msg-copy');
  if (copy) {
    let code = '';
    if (copy.classList.contains('msg-copy')) {
      const msgEl = copy.closest('.msg-agent');
      const m = state.current && state.current.messages.find((x) => x.id === msgEl.dataset.id);
      code = m ? m.parts.filter((p) => p.t === 'text').map((p) => extractMarker(p.text).text).join('\n\n').trim() : '';
    } else code = copy.closest('.codeblock').querySelector('code').textContent;
    navigator.clipboard.writeText(code).then(() => {
      clearTimeout(copy._t);
      copy.classList.add('done');
      copy.innerHTML = icon('check'); morphIn(copy);
      copy._t = setTimeout(() => { copy.classList.remove('done'); copy.innerHTML = icon('copy'); morphIn(copy); }, 1400);
    }, () => toast(L('Copie impossible', 'Could not copy')));
    return;
  }
  const head = e.target.closest('.tools-head');
  if (head) {
    const box = head.closest('.tools');
    const open = !box.classList.contains('open');
    box.classList.toggle('open', open);
    head.setAttribute('aria-expanded', String(open));
    state.groupOpen.set(box.dataset.key, open);
    const seg = box.parentElement;
    if (seg && seg._html) seg._html = seg._html.replace(`<div class="tools${open ? '' : ' open'}" data-key`, `<div class="tools${open ? ' open' : ''}" data-key`)
      .replace(`<button class="tools-head" aria-expanded="${!open}">`, `<button class="tools-head" aria-expanded="${open}">`);
    return;
  }
  const row = e.target.closest('.tool-row');
  if (row && row.hasAttribute('aria-expanded')) {
    const t = row.closest('.tool');
    const open = !t.classList.contains('open');
    t.classList.toggle('open', open);
    row.setAttribute('aria-expanded', String(open));
    if (open) state.openTools.add(t.dataset.tool); else state.openTools.delete(t.dataset.tool);
    const seg = t.closest('.seg');
    if (seg && seg._html) {
      const id = esc(t.dataset.tool);
      seg._html = seg._html.replace(`<div class="tool${open ? '' : ' open'}" data-tool="${id}"><button class="tool-row" aria-expanded="${!open}">`,
        `<div class="tool${open ? ' open' : ''}" data-tool="${id}"><button class="tool-row" aria-expanded="${open}">`);
    }
    return;
  }
});

// Renommer : double-clic sur le titre.
const titleEl = $('#convTitle');
titleEl.addEventListener('dblclick', startRename);
titleEl.addEventListener('keydown', (e) => {
  if (titleEl.isContentEditable) {
    if (e.key === 'Enter') { e.preventDefault(); titleEl.blur(); }
    if (e.key === 'Escape') { titleEl.textContent = state.current.title; titleEl.blur(); }
  } else if (e.key === 'F2' || e.key === 'Enter') startRename();
});
titleEl.addEventListener('blur', () => {
  if (!titleEl.isContentEditable) return;
  titleEl.contentEditable = 'false';
  const t = titleEl.textContent.trim();
  if (state.current && t && t !== state.current.title) {
    state.current.title = t;
    send({ type: 'renameConversation', id: state.current.id, title: t });
  } else renderHeader();
});
function startRename() {
  if (!state.current) return;
  titleEl.contentEditable = 'true';
  titleEl.focus();
  document.getSelection().selectAllChildren(titleEl);
}

// Vérification.
$('#checkList').addEventListener('click', (e) => {
  const b = e.target.closest('[data-fix]');
  if (b) send({ type: 'fix', id: b.dataset.fix });
});
magnet($('#fixAll'), $('.sheet-foot'));
$('#fixAll').addEventListener('click', () => {
  const ids = state.checks.items.filter((i) => i.fix && i.status !== 'ok').map((i) => i.id)
    .sort((a, b) => FIX_ORDER.indexOf(a) - FIX_ORDER.indexOf(b));
  send({ type: 'fixAll', ids });
});
$('#recheck').addEventListener('click', () => send({ type: 'recheck' }));
$('#checkContinue').addEventListener('click', () => { state.checksShownOnce = true; closeChecks(); });

// Aide et raccourcis.
let helpReturn = null;
function openHelp() {
  helpReturn = document.activeElement;
  reveal($('#helpOverlay'));
  hideTip();
  $('#helpClose').focus();
}
function closeHelp() {
  leave($('#helpOverlay'), 150);
  if (helpReturn && helpReturn.isConnected) helpReturn.focus(); else $('#input').focus();
}
$('#helpBtn').addEventListener('click', openHelp);
$('#helpClose').addEventListener('click', closeHelp);
$('#helpOverlay').addEventListener('mousedown', (e) => { if (e.target === e.currentTarget) closeHelp(); });

// Fenêtres modales : le focus reste à l'intérieur (Tab boucle), Échap ferme.
document.addEventListener('keydown', (e) => {
  const ov = [$('#helpOverlay'), $('#checkOverlay')].find(isOpen);
  if (!ov) return;
  if (e.key === 'Escape') {
    e.preventDefault(); e.stopImmediatePropagation();
    if (ov.id === 'helpOverlay') closeHelp();
    else if (!$('#checkContinue').disabled) $('#checkContinue').click();
    return;
  }
  if (e.key !== 'Tab') return;
  const items = [...ov.querySelectorAll('button, [href], input, [tabindex]:not([tabindex="-1"])')].filter((n) => !n.disabled && !n.hidden && n.offsetParent);
  if (!items.length) { e.preventDefault(); return; }
  const first = items[0], last = items[items.length - 1];
  if (e.shiftKey && (document.activeElement === first || !ov.contains(document.activeElement))) { e.preventDefault(); last.focus(); }
  else if (!e.shiftKey && (document.activeElement === last || !ov.contains(document.activeElement))) { e.preventDefault(); first.focus(); }
}, true);
$('#envCard').addEventListener('click', () => { openChecks(); send({ type: 'recheck' }); });
$('#envBannerFix').addEventListener('click', openChecks);

// Barre latérale : repliable sur grand écran (mémorisé), tiroir sur écran étroit.
const narrow = matchMedia('(max-width: 980px)');
function setCollapsed(on) {
  $('.app').classList.toggle('collapsed', on);
  try { localStorage.setItem('clodex.sidebar', on ? 'collapsed' : 'open'); } catch {}
}
function toggleSidebar() {
  if (narrow.matches) $('.app').classList.toggle('sidebar-open');
  else setCollapsed(!$('.app').classList.contains('collapsed'));
}
try { if (localStorage.getItem('clodex.sidebar') === 'collapsed') $('.app').classList.add('collapsed'); } catch {}
requestAnimationFrame(() => requestAnimationFrame(() => $('.app').classList.add('ready')));
// Écran étroit : un clic sur le voile referme le tiroir.
$('.main').addEventListener('mousedown', (e) => {
  if (e.target === e.currentTarget && $('.app').classList.contains('sidebar-open')) $('.app').classList.remove('sidebar-open');
});
$('#sidebarToggle').addEventListener('click', toggleSidebar);
$('#sideCollapse').addEventListener('click', toggleSidebar);
$('#topNewConv').addEventListener('click', newConversation);
$('#convSearch').addEventListener('input', renderConvList);
$('#convSearch').addEventListener('keydown', (e) => {
  if (e.key === 'Escape' && e.target.value) { e.stopPropagation(); e.target.value = ''; renderConvList(); }
  if (e.key === 'Enter') { const first = $('#convList .conv-open'); if (first) first.click(); }
});

document.addEventListener('keydown', (e) => {
  if (e.ctrlKey && (e.key === 'n' || e.key === 'N')) { e.preventDefault(); newConversation(); }
  if (e.ctrlKey && (e.key === 'm' || e.key === 'M')) { e.preventDefault(); toggleVoice(); }
  if (e.ctrlKey && (e.key === 'b' || e.key === 'B')) { e.preventDefault(); toggleSidebar(); }
  if (e.ctrlKey && (e.key === 'k' || e.key === 'K')) {
    e.preventDefault();
    if (narrow.matches) $('.app').classList.add('sidebar-open'); else if ($('.app').classList.contains('collapsed')) setCollapsed(false);
    $('#convSearch').focus(); $('#convSearch').select();
  }
  if (e.key === 'F1') { e.preventDefault(); openHelp(); }
  if (e.ctrlKey && !e.shiftKey && (e.key === 'z' || e.key === 'Z') && toastState && toastState.action && toastState.action.undo && !isEditable(document.activeElement)) {
    e.preventDefault(); runToastAction();
  }
  if (e.key === 'Escape') {
    hideTip();
    if (closeMenus()) return;
    if (isOpen($('#duoPopover'))) { togglePopover(false); $('#duoPill').focus(); return; }
    if ($('.app').classList.contains('sidebar-open')) { $('.app').classList.remove('sidebar-open'); return; }
    // Comme dans Claude Code : Échap interrompt les agents (sauf pendant un renommage).
    if (!titleEl.isContentEditable && (document.activeElement === $('#input') || document.activeElement === document.body)) stopRun();
  }
});

// ------------------------------------------------------------------ modèles (sous la saisie)
const EFFORTS = {
  claude: EN ? { '': 'Auto', low: 'Low', medium: 'Medium', high: 'High', xhigh: 'Extra high', max: 'Max' }
    : { '': 'Auto', low: 'Bas', medium: 'Moyen', high: 'Élevé', xhigh: 'Très élevé', max: 'Max' },
  codex: EN ? { '': 'Auto', minimal: 'Minimal', low: 'Low', medium: 'Medium', high: 'High', xhigh: 'Extra high' }
    : { '': 'Auto', minimal: 'Minimal', low: 'Bas', medium: 'Moyen', high: 'Élevé', xhigh: 'Très élevé' },
};
const AGENT_GLYPH = { claude: brand('claude', 'glyph'), codex: brand('codex', 'glyph') };
const modelList = (agent) => ((state.models && state.models[agent]) || []).filter((m) => m.id);
function defaultModelId(agent) {
  const raw = (state.limits[agent] && state.limits[agent].defaultModel) || '';
  if (!raw) return '';
  const hit = modelList(agent).find((m) => m.id === raw || raw.toLowerCase().includes(m.id.toLowerCase()));
  return hit ? hit.id : raw;
}
function currentModel(agent) {
  const s = settings();
  const id = s[agent + 'Model'] || defaultModelId(agent);
  const m = modelList(agent).find((x) => x.id === id);
  return m || { id, label: id || L('Par défaut', 'Default') };
}
function effortList(agent) {
  const M = state.models || {};
  if (agent === 'codex') {
    const cm = modelList('codex').find((m) => m.id === currentModel('codex').id);
    const list = cm && cm.efforts && cm.efforts.length ? cm.efforts : (M.codexEfforts || []);
    return ['', ...list];
  }
  return ['', ...(M.claudeEfforts || ['low', 'medium', 'high', 'xhigh', 'max'])];
}
const roleOf = (agent) => (settings().planner === agent ? L('Architecte', 'Architect') : L('Développeur', 'Developer'));

function renderMeta() {
  const s = settings();
  for (const agent of ['claude', 'codex']) {
    const btn = $(agent === 'claude' ? '#modelBtnClaude' : '#modelBtnCodex');
    const m = currentModel(agent);
    const eff = EFFORTS[agent][s[agent + 'Effort'] || ''] || s[agent + 'Effort'];
    btn.className = `model-btn ${agent}`;
    btn.dataset.tip = L(`${AGENTS[agent]} · ${roleOf(agent)}\nModèle : ${m.label}\nEffort : ${eff}`, `${AGENTS[agent]} · ${roleOf(agent)}\nModel: ${m.label}\nEffort: ${eff}`);
    btn.setAttribute('aria-label', L(`${AGENTS[agent]}, ${roleOf(agent).toLowerCase()} : modèle ${m.label}, effort ${eff}`, `${AGENTS[agent]}, ${roleOf(agent).toLowerCase()}: model ${m.label}, effort ${eff}`));
    setHtml(btn, `${AGENT_GLYPH[agent]}<span class="mb-name">${esc(m.label)}</span><span class="mb-effort">${esc(eff)}</span>` +
      `<svg class="icon mb-chev" aria-hidden="true"><use href="#i-chevron"/></svg>`);
  }
  renderUsageBtn();
}

// ------------------------------------------------------------------ menus flottants
let menuAgent = null;
function placeAbove(menu, anchor, align = 'left') {
  reveal(menu);
  hideTip();
  const r = anchor.getBoundingClientRect();
  const w = menu.offsetWidth, h = menu.offsetHeight;
  let left = align === 'right' ? r.right - w : r.left;
  left = Math.max(8, Math.min(left, window.innerWidth - w - 8));
  const top = Math.max(8, r.top - h - 8);
  menu.style.left = `${left}px`;
  menu.style.top = `${top}px`;
  menu.style.transformOrigin = `${align === 'right' ? 'right' : 'left'} bottom`;
}
function closeMenus() {
  let closed = false;
  clearTimeout(subCloseT);
  for (const id of ['#modelMenu', '#subMenu', '#plusMenu', '#usagePop']) {
    const m = $(id);
    if (isOpen(m)) { leave(m); closed = true; }
  }
  document.querySelectorAll('[aria-expanded="true"].model-btn, #plusBtn[aria-expanded="true"], #usageBtn[aria-expanded="true"]')
    .forEach((b) => b.setAttribute('aria-expanded', 'false'));
  menuAgent = null;
  if (!$('#slashMenu').hidden) { closeSlash(); closed = true; }
  return closed;
}

function renderModelMenu(agent) {
  const s = settings();
  const cur = currentModel(agent).id;
  const def = defaultModelId(agent);
  const models = modelList(agent);
  const eff = s[agent + 'Effort'] || '';
  let h = `<div class="menu-head">${brand(agent)}${AGENTS[agent]} · ${roleOf(agent)}</div>` +
    `<div class="menu-label">${L('Modèle', 'Model')}</div>`;
  if (!models.length) h += `<div class="menu-empty">${L('Chargement des modèles…', 'Loading models…')}</div>`;
  models.slice(0, 9).forEach((m, i) => {
    const on = m.id === cur;
    h += `<button class="menu-item${on ? ' on' : ''}" role="menuitemradio" aria-checked="${on}" data-model="${esc(m.id)}" title="${esc(m.hint || '')}">` +
      `<span class="mi-label">${esc(m.label)}</span>` +
      (m.id === def ? `<span class="mi-badge">${icon('info')}${L('Par défaut', 'Default')}</span>` : '') +
      `<span class="mi-right">${on ? icon('check', 'mi-check') : `<kbd>${i + 1}</kbd>`}</span></button>`;
  });
  h += `<div class="menu-sep"></div>` +
    `<button class="menu-item has-sub" role="menuitem" aria-haspopup="menu" data-sub="effort"><span class="mi-label">Effort</span>` +
    `<span class="mi-right">${esc(EFFORTS[agent][eff] || eff)}${icon('chevron', 'mi-chev')}</span></button>`;
  if (models.length > 9) {
    h += `<button class="menu-item has-sub" role="menuitem" aria-haspopup="menu" data-sub="more"><span class="mi-label">${L('Plus de modèles', 'More models')}</span>` +
      `<span class="mi-right">${icon('chevron', 'mi-chev')}</span></button>`;
  }
  h += `<div class="menu-sep"></div>` +
    `<button class="menu-item" role="menuitem" data-swap="1"><span class="mi-label">${L('Rôle', 'Role')}</span>` +
    `<span class="mi-right">${roleOf(agent)}${icon('swap', 'mi-chev')}</span></button>`;
  $('#modelMenu').innerHTML = h;
}

function openModelMenu(agent, btn) {
  const wasOpen = menuAgent === agent && isOpen($('#modelMenu'));
  closeMenus();
  if (wasOpen) return;
  menuAgent = agent;
  renderModelMenu(agent);
  btn.setAttribute('aria-expanded', 'true');
  placeAbove($('#modelMenu'), btn, 'left');
  const on = $('#modelMenu .menu-item.on') || $('#modelMenu .menu-item');
  if (on) on.focus({ preventScroll: true });
}

function openSubMenu(kind, row) {
  const agent = menuAgent;
  if (!agent) return;
  const sub = $('#subMenu');
  const s = settings();
  let h = '';
  if (kind === 'effort') {
    const cur = s[agent + 'Effort'] || '';
    h = `<div class="menu-label">${L('Effort de raisonnement', 'Reasoning effort')}</div>` + effortList(agent).map((e) =>
      `<button class="menu-item${e === cur ? ' on' : ''}" role="menuitemradio" aria-checked="${e === cur}" data-effort="${esc(e)}">` +
      `<span class="mi-label">${esc(EFFORTS[agent][e] || e)}</span><span class="mi-right">${e === cur ? icon('check', 'mi-check') : ''}</span></button>`).join('');
  } else {
    const cur = currentModel(agent).id;
    h = `<div class="menu-label">${L('Plus de modèles', 'More models')}</div>` + modelList(agent).slice(9).map((m) =>
      `<button class="menu-item${m.id === cur ? ' on' : ''}" role="menuitemradio" data-model="${esc(m.id)}">` +
      `<span class="mi-label">${esc(m.label)}</span><span class="mi-right">${m.id === cur ? icon('check', 'mi-check') : ''}</span></button>`).join('');
  }
  sub.innerHTML = h;
  sub.dataset.kind = kind;
  reveal(sub);
  const mr = $('#modelMenu').getBoundingClientRect(), rr = row.getBoundingClientRect();
  let left = mr.right + 6;
  if (left + sub.offsetWidth > window.innerWidth - 8) left = mr.left - sub.offsetWidth - 6;
  const top = Math.max(8, Math.min(rr.top - 8, window.innerHeight - sub.offsetHeight - 8));
  sub.style.left = `${left}px`;
  sub.style.top = `${top}px`;
  sub.style.transformOrigin = left > mr.left ? 'left top' : 'right top';
}

function pickModel(agent, id) {
  const patch = { [agent + 'Model']: id };
  if (agent === 'codex') {
    // L'effort choisi doit exister pour le nouveau modèle.
    const m = modelList('codex').find((x) => x.id === id);
    const eff = settings().codexEffort;
    if (eff && m && m.efforts && m.efforts.length && !m.efforts.includes(eff)) patch.codexEffort = '';
  }
  saveSettings(patch);
}

function menuClick(e) {
  const item = e.target.closest('.menu-item');
  if (!item) return;
  const agent = menuAgent;
  if (item.dataset.sub) { openSubMenu(item.dataset.sub, item); return; }
  if (item.dataset.model !== undefined) { pickModel(agent, item.dataset.model); closeMenus(); return; }
  if (item.dataset.effort !== undefined) { saveSettings({ [agent + 'Effort']: item.dataset.effort }); closeMenus(); return; }
  if (item.dataset.swap) { saveSettings({ planner: other(settings().planner) }); renderModelMenu(agent); return; }
}
$('#modelMenu').addEventListener('click', menuClick);
$('#subMenu').addEventListener('click', menuClick);
// Le sous-menu ne se ferme qu'après 250 ms : on peut le rejoindre en diagonale en survolant d'autres lignes.
let subCloseT = 0;
$('#modelMenu').addEventListener('mouseover', (e) => {
  const row = e.target.closest('.menu-item');
  if (!row) return;
  clearTimeout(subCloseT);
  if (row.dataset.sub) { if (!isOpen($('#subMenu')) || $('#subMenu').dataset.kind !== row.dataset.sub) openSubMenu(row.dataset.sub, row); }
  else if (isOpen($('#subMenu'))) subCloseT = setTimeout(() => { $('#subMenu').hidden = true; }, 250);
});
$('#subMenu').addEventListener('mouseenter', () => clearTimeout(subCloseT));
$('#modelBtnClaude').addEventListener('click', (e) => { e.stopPropagation(); openModelMenu('claude', e.currentTarget); });
$('#modelBtnCodex').addEventListener('click', (e) => { e.stopPropagation(); openModelMenu('codex', e.currentTarget); });

// Clavier dans les menus : flèches, chiffres 1–9, Échap.
document.addEventListener('keydown', (e) => {
  const menu = isOpen($('#subMenu')) && $('#subMenu').contains(document.activeElement) ? $('#subMenu')
    : isOpen($('#modelMenu')) ? $('#modelMenu') : isOpen($('#plusMenu')) ? $('#plusMenu') : null;
  if (!menu) return;
  const items = [...menu.querySelectorAll('.menu-item')];
  const i = items.indexOf(document.activeElement);
  if (e.key === 'ArrowDown' || e.key === 'ArrowUp') {
    e.preventDefault();
    const n = items.length;
    items[(i + (e.key === 'ArrowDown' ? 1 : -1) + n) % n].focus();
  } else if (e.key === 'ArrowRight' && document.activeElement && document.activeElement.dataset.sub) {
    e.preventDefault();
    openSubMenu(document.activeElement.dataset.sub, document.activeElement);
    const f = $('#subMenu .menu-item.on') || $('#subMenu .menu-item');
    if (f) f.focus();
  } else if (e.key === 'ArrowLeft' && menu.id === 'subMenu') {
    e.preventDefault();
    $('#subMenu').hidden = true;
    const row = $('#modelMenu .has-sub');
    if (row) row.focus();
  } else if (menu.id === 'modelMenu' && /^[1-9]$/.test(e.key) && menuAgent) {
    const m = modelList(menuAgent)[Number(e.key) - 1];
    if (m) { e.preventDefault(); pickModel(menuAgent, m.id); closeMenus(); }
  }
});
document.addEventListener('mousedown', (e) => {
  if (e.target.closest('.menu, .model-btn, #plusBtn, #usageBtn, #slashMenu, #input')) return;
  closeMenus();
});
window.addEventListener('resize', () => { if (host) closeMenus(); });

// ------------------------------------------------------------------ « + » : fichiers et dossier
$('#plusBtn').addEventListener('click', (e) => {
  e.stopPropagation();
  const open = !isOpen($('#plusMenu'));
  closeMenus();
  if (!open) return;
  e.currentTarget.setAttribute('aria-expanded', 'true');
  placeAbove($('#plusMenu'), e.currentTarget, 'left');
  $('#plusMenu .menu-item').focus();
});
$('#plusMenu').addEventListener('click', (e) => {
  const it = e.target.closest('[data-plus]');
  if (!it) return;
  closeMenus();
  if (it.dataset.plus === 'files') send({ type: 'pickFiles' });
  else send({ type: 'pickFolder', current: settings().workspace || '' });
});
function renderAttachments() {
  const box = $('#attachments');
  box.hidden = !state.attachments.length;
  box.innerHTML = state.attachments.map((p, i) =>
    `<span class="attach" title="${esc(p)}">${icon('file')}<span class="attach-name">${esc(folderName(p))}</span>` +
    `<button type="button" class="attach-del" data-i="${i}" aria-label="${L('Retirer', 'Remove')} ${esc(folderName(p))}">${icon('x')}</button></span>`).join('');
}
$('#attachments').addEventListener('click', (e) => {
  const b = e.target.closest('.attach-del');
  if (!b) return;
  state.attachments.splice(Number(b.dataset.i), 1);
  renderAttachments();
  updateSendState();
});

// ------------------------------------------------------------------ limites et contexte
const fmtTok = (n) => (n >= 1e6 ? `${+(n / 1e6).toFixed(n % 1e6 ? 1 : 0)} M` : n >= 1e3 ? `${Math.round(n / 1e3)} k` : String(n));
function ctxFor(agent) {
  const c = state.current && state.current.context && state.current.context[agent];
  return c && c.window ? { ...c, pct: Math.min(100, Math.round((c.used / c.window) * 100)) } : null;
}
function sessionWindow(agent) {
  const lim = state.limits[agent];
  const w = (lim && lim.windows) || [];
  return w.find((x) => x.id === 'session') || w[0] || null;
}
function ring(pct, agent) {
  const r = 7, c = 2 * Math.PI * r;
  const v = pct == null ? 0 : Math.max(0, Math.min(100, pct));
  return `<svg class="ring ${agent}" viewBox="0 0 18 18" aria-hidden="true"><circle cx="9" cy="9" r="${r}" class="ring-track"/>` +
    `<circle cx="9" cy="9" r="${r}" class="ring-val" stroke-dasharray="${(c * v) / 100} ${c}" transform="rotate(-90 9 9)"/></svg>`;
}
function renderUsageBtn() {
  const parts = ['claude', 'codex'].map((agent) => {
    const ctx = ctxFor(agent);
    const sw = sessionWindow(agent);
    const pct = sw ? Math.round(sw.usedPercent) : null;
    const warn = pct != null && pct >= 80 ? ' warn' : '';
    return `<span class="ub-item ${agent}${warn}">${ring(pct, agent)}` +
      `<span class="ub-val">${pct == null ? '—' : `${pct} %`}</span></span>`;
  });
  const btn = $('#usageBtn');
  const prev = btn._vals || {};
  setHtml(btn, parts.join(''));
  const vals = {};
  ['claude', 'codex'].forEach((agent) => {
    const sw = sessionWindow(agent);
    const pct = sw ? Math.round(sw.usedPercent) : null;
    vals[agent] = { pct };
    const p = prev[agent];
    const item = btn.querySelector(`.ub-item.${agent}`);
    if (!p || !item) return;
    const val = item.querySelector('.ub-val');
    if (pct != null && p.pct != null && p.pct !== pct) countTo(val, p.pct, pct);
    const arc = item.querySelector('.ring-val');
    if (arc && pct != null && p.pct != null && p.pct !== pct && !calm()) {
      const c = 2 * Math.PI * Number(arc.getAttribute('r'));
      arc.animate([{ strokeDasharray: `${(c * p.pct) / 100} ${c}` }, { strokeDasharray: arc.getAttribute('stroke-dasharray') }], { duration: 600, easing: 'cubic-bezier(0.22, 1, 0.36, 1)' });
    }
  });
  btn._vals = vals;
  const t = ['claude', 'codex'].map((a) => {
    const ctx = ctxFor(a), sw = sessionWindow(a);
    return L(`${AGENTS[a]} : ${sw ? `${Math.round(sw.usedPercent)} % de la session (5 h)` : 'limites inconnues'}${ctx ? ` · contexte ${ctx.pct} %` : ''}`,
      `${AGENTS[a]}: ${sw ? `${Math.round(sw.usedPercent)}% of the session (5 h)` : 'limits unknown'}${ctx ? ` · context ${ctx.pct}%` : ''}`);
  });
  btn.dataset.tip = `${t.join('\n')}\n${L('Cliquez pour le détail', 'Click for details')}`;
  btn.setAttribute('aria-label', `${L('Limites d\'utilisation.', 'Usage limits.')} ${t.join('. ')}`);
}

// Heure de réinitialisation : époque (Codex) ou texte « Dec 13, 9:20pm » + fuseau (Claude).
const MONTHS = { jan: 0, feb: 1, mar: 2, apr: 3, may: 4, jun: 5, jul: 6, aug: 7, sep: 8, oct: 9, nov: 10, dec: 11 };
function tzOffsetMs(utcMs, tz) {
  try {
    const f = new Intl.DateTimeFormat('en-US', { timeZone: tz, hourCycle: 'h23', year: 'numeric', month: 'numeric', day: 'numeric', hour: 'numeric', minute: 'numeric', second: 'numeric' });
    const p = Object.fromEntries(f.formatToParts(new Date(utcMs)).map((x) => [x.type, x.value]));
    return Date.UTC(+p.year, +p.month - 1, +p.day, +p.hour, +p.minute, +p.second) - utcMs;
  } catch { return -new Date(utcMs).getTimezoneOffset() * 60000; }
}
function resetEpoch(w) {
  if (w.resetsAt) return w.resetsAt * 1000;
  const m = /([A-Za-z]{3})[a-z]*\s+(\d{1,2})(?:,\s*(\d{1,2})(?::(\d{2}))?\s*(am|pm))?/i.exec(w.resetsText || '');
  if (!m) return null;
  const now = new Date();
  let h = m[3] ? +m[3] % 12 + (m[5].toLowerCase() === 'pm' ? 12 : 0) : 0;
  let y = now.getFullYear();
  const mon = MONTHS[m[1].toLowerCase()];
  if (mon == null) return null;
  if (mon < now.getMonth() - 6) y += 1;
  const guess = Date.UTC(y, mon, +m[2], h, m[4] ? +m[4] : 0);
  return guess - tzOffsetMs(guess, w.resetsTz || Intl.DateTimeFormat().resolvedOptions().timeZone);
}
function fmtReset(w) {
  const t = resetEpoch(w);
  if (!t) return w.resetsText ? `${L('réinit.', 'resets')} ${w.resetsText}` : '';
  const d = new Date(t), now = Date.now();
  if (t <= now) return L('réinitialisée', 'reset');
  const hm = d.toLocaleTimeString(LOCALE, { hour: '2-digit', minute: '2-digit' });
  if (t - now < 864e5 && d.getDate() === new Date().getDate()) return L(`réinit. à ${hm}`, `resets at ${hm}`);
  if (t - now < 2 * 864e5) return L(`réinit. demain ${hm}`, `resets tomorrow ${hm}`);
  return `${L('réinit.', 'resets')} ${d.toLocaleDateString(LOCALE, { weekday: 'short', day: 'numeric' })} ${hm}`;
}
function bar(pct, agent) {
  const v = Math.max(0, Math.min(100, pct));
  return `<span class="ubar ${agent}${v >= 80 ? ' warn' : ''}"><span style="width:${v}%"></span></span>`;
}
function renderUsagePop() {
  const pop = $('#usagePop');
  let h = '';
  for (const agent of ['claude', 'codex']) {
    const lim = state.limits[agent] || {};
    const plan = agent === 'claude' ? state.checks && state.checks.claude && state.checks.claude.plan
      : (lim.plan || (state.checks && state.checks.codex && state.checks.codex.plan));
    h += `<section class="usage-sec"><div class="usage-head">${brand(agent)}${AGENTS[agent]}` +
      `${plan ? `<span class="usage-plan">${esc(cap(plan))}</span>` : ''}</div>`;
    const ctx = ctxFor(agent);
    h += `<div class="usage-row"><span class="ur-label">${L('Contexte', 'Context')}</span>` +
      (ctx ? `${bar(ctx.pct, agent)}<span class="ur-val">${ctx.pct} %</span><span class="ur-sub">${fmtTok(ctx.used)} / ${fmtTok(ctx.window)} ${L('jetons', 'tokens')}</span>`
        : `<span class="ur-sub wide">${L('Disponible après une première réponse dans cette conversation', 'Available after a first answer in this conversation')}</span>`) + `</div>`;
    const ws = lim.windows || [];
    if (!ws.length) h += `<div class="usage-row"><span class="ur-label">${L('Limites', 'Limits')}</span><span class="ur-sub wide">${L('Lecture en cours…', 'Loading…')}</span></div>`;
    for (const w of ws) {
      const pct = Math.round(w.usedPercent);
      h += `<div class="usage-row"><span class="ur-label">${esc(w.label)}</span>${bar(pct, agent)}` +
        `<span class="ur-val">${pct} %</span><span class="ur-sub">${esc(fmtReset(w))}</span></div>`;
    }
    h += `</section>`;
  }
  const upd = Math.max(...['claude', 'codex'].map((a) => (state.limits[a] && state.limits[a].updated) || 0));
  h += `<div class="usage-foot"><span>${upd ? `${L('Mis à jour à', 'Updated at')} ${new Date(upd).toLocaleTimeString(LOCALE, { hour: '2-digit', minute: '2-digit' })}` : ''}</span>` +
    `<button class="link-btn" id="usageRefresh">${icon('refresh')}${L('Actualiser', 'Refresh')}</button></div>`;
  pop.innerHTML = h;
}
$('#usageBtn').addEventListener('click', (e) => {
  e.stopPropagation();
  const open = !isOpen($('#usagePop'));
  closeMenus();
  if (!open) return;
  renderUsagePop();
  e.currentTarget.setAttribute('aria-expanded', 'true');
  placeAbove($('#usagePop'), e.currentTarget, 'right');
  send({ type: 'refreshUsage', workspace: settings().workspace || '' });
});
$('#usagePop').addEventListener('click', (e) => {
  if (e.target.closest('#usageRefresh')) send({ type: 'refreshUsage', workspace: settings().workspace || '' });
});

// ------------------------------------------------------------------ commandes « / »
const slash = { col: 'claude', idx: 0, lists: { claude: [], codex: [] } };
function slashQuery() {
  const v = $('#input').value;
  const m = /^\s*(?:@(claude|codex)\s+)?\/([^\s]*)$/i.exec(v);
  return m ? { agent: m[1] ? m[1].toLowerCase() : null, q: m[2].toLowerCase() } : null;
}
function filterCmds(list, q) {
  if (!list) return null;
  const a = [], b = [];
  for (const c of list) {
    const n = c.name.toLowerCase();
    if (!q || n.startsWith(q)) a.push(c);
    else if (n.includes(q) || (c.desc || '').toLowerCase().includes(q)) b.push(c);
  }
  return [...a, ...b].slice(0, 80);
}
function updateSlash() {
  const q = slashQuery();
  if (!q) { closeSlash(); return; }
  slash.q = q;
  slash.lists.claude = filterCmds(state.commands.claude, q.q);
  slash.lists.codex = filterCmds(state.commands.codex, q.q);
  if (q.agent) slash.col = q.agent;
  else if (!(slash.lists[slash.col] || []).length && (slash.lists[other(slash.col)] || []).length) slash.col = other(slash.col);
  slash.idx = Math.min(slash.idx, Math.max(0, (slash.lists[slash.col] || []).length - 1));
  if ($('#slashMenu').hidden) { slash.idx = 0; $('#slashMenu').hidden = false; $('#input').setAttribute('aria-expanded', 'true'); }
  renderSlash();
}
function renderSlash() {
  for (const agent of ['claude', 'codex']) {
    const box = $(agent === 'claude' ? '#slashClaude' : '#slashCodex');
    const list = slash.lists[agent];
    const col = box.closest('.slash-col');
    col.classList.toggle('active', slash.col === agent);
    col.classList.toggle('dim', !!(slash.q && slash.q.agent && slash.q.agent !== agent));
    if (list == null) { box.innerHTML = `<div class="slash-empty">${L('Chargement…', 'Loading…')}</div>`; continue; }
    if (!list.length) { box.innerHTML = `<div class="slash-empty">${L('Aucune commande', 'No commands')}</div>`; continue; }
    box.innerHTML = list.map((c, i) => {
      const on = slash.col === agent && slash.idx === i;
      return `<button type="button" class="slash-item${on ? ' on' : ''}" role="option" id="slash-${agent}-${i}" aria-selected="${on}" tabindex="-1" data-agent="${agent}" data-i="${i}">` +
        `<span class="slash-name">${esc(c.insert || '/' + c.name)}</span><span class="slash-desc">${esc(c.desc || '')}</span></button>`;
    }).join('');
    const on = box.querySelector('.slash-item.on');
    if (on) { on.scrollIntoView({ block: 'nearest' }); $('#input').setAttribute('aria-activedescendant', on.id); }
  }
}
function closeSlash() { $('#slashMenu').hidden = true; slash.q = null; $('#input').removeAttribute('aria-activedescendant'); $('#input').setAttribute('aria-expanded', 'false'); }
function applySlash(agent, i) {
  const c = (slash.lists[agent] || [])[i];
  if (!c) return;
  const input = $('#input');
  input.value = `@${agent} ${c.insert || '/' + c.name} `;
  closeSlash();
  autosize();
  updateSendState();
  input.focus();
  input.setSelectionRange(input.value.length, input.value.length);
}
function slashKey(e) {
  if ($('#slashMenu').hidden) return false;
  const list = slash.lists[slash.col] || [];
  if (e.key === 'ArrowDown' || e.key === 'ArrowUp') {
    e.preventDefault();
    if (list.length) slash.idx = (slash.idx + (e.key === 'ArrowDown' ? 1 : -1) + list.length) % list.length;
    renderSlash();
    return true;
  }
  if ((e.key === 'ArrowLeft' || e.key === 'ArrowRight') && !(slash.q && slash.q.agent)) {
    const to = e.key === 'ArrowLeft' ? 'claude' : 'codex';
    if (to !== slash.col) { e.preventDefault(); slash.col = to; slash.idx = Math.min(slash.idx, Math.max(0, (slash.lists[to] || []).length - 1)); renderSlash(); return true; }
    return false;
  }
  if ((e.key === 'Enter' && !e.shiftKey) || e.key === 'Tab') {
    if (!list.length) return false;
    e.preventDefault();
    applySlash(slash.col, slash.idx);
    return true;
  }
  if (e.key === 'Escape') { e.preventDefault(); e.stopPropagation(); closeSlash(); return true; }
  return false;
}
$('#slashMenu').addEventListener('mousedown', (e) => e.preventDefault());
$('#slashMenu').addEventListener('click', (e) => {
  const it = e.target.closest('.slash-item');
  if (it) applySlash(it.dataset.agent, Number(it.dataset.i));
});

// ------------------------------------------------------------------ dictée vocale
function renderMic() {
  const b = $('#micBtn');
  const v = state.voice;
  b.classList.toggle('listening', v.state === 'listening');
  b.classList.toggle('busy', v.state === 'loading' || v.state === 'finishing');
  b.classList.toggle('installing', !v.installed);
  b.setAttribute('aria-pressed', String(v.state === 'listening'));
  b.dataset.tip = !v.installed
    ? (v.progress != null ? L(`Installation du modèle de dictée : ${v.progress} %`, `Installing the dictation model: ${v.progress}%`) : L('Installation du modèle de dictée…', 'Installing the dictation model…'))
    : v.state === 'listening' ? L('Arrêter la dictée (Ctrl+M)', 'Stop dictation (Ctrl+M)') : L('Dicter (Ctrl+M)', 'Dictate (Ctrl+M)');
  b.style.setProperty('--progress', v.installed || v.progress == null ? '0' : String(v.progress / 100));
  const line = $('#voiceLine');
  const active = v.state !== 'idle';
  line.hidden = !active;
  if (active) {
    const what = v.state === 'loading' ? L('Chargement du modèle de dictée…', 'Loading the dictation model…')
      : v.state === 'finishing' ? L('Fin de la transcription…', 'Finishing the transcription…')
      : L('Écoute… parlez naturellement, le texte s\'écrit à chaque pause', 'Listening… speak naturally, the text appears at each pause');
    const pend = v.pending > 0 ? ` · ${plural(v.pending, L('phrase en cours', 'sentence pending'), L('phrases en cours', 'sentences pending'))}` : '';
    line.innerHTML = `<span class="voice-dot"></span><span>${esc(what)}${esc(pend)}</span>` +
      `<button type="button" class="link-btn" id="voiceStopBtn">${v.state === 'listening' ? L('Terminer', 'Finish') : ''}</button>`;
  }
  renderOrbStage();
}
function toggleVoice() {
  const v = state.voice;
  if (!v.installed) {
    toast(v.progress != null ? L(`Le modèle de dictée se télécharge (${v.progress} %)…`, `The dictation model is downloading (${v.progress}%)…`) : L('Le modèle de dictée s\'installe…', 'The dictation model is installing…'));
    return;
  }
  if (v.state === 'listening') { send({ type: 'voiceStop' }); return; }
  if (v.state !== 'idle') return;
  const input = $('#input');
  v.base = input.value.replace(/\s+$/, '');
  v.text = '';
  v.pending = 0;
  v.state = 'loading';
  send({ type: 'voiceStart' });
  renderMic();
  input.focus();
}
function voiceReset() {
  Object.assign(state.voice, { state: 'idle', text: '', pending: 0 });
  if (bigOrb) bigOrb.level = 0;
  renderMic();
}
function voiceState(m) {
  if (m.error) toast(m.error);
  state.voice.state = m.state;
  if (m.state === 'idle') state.voice.pending = 0;
  renderMic();
}
function voiceLevel(level) {
  if (bigOrb) bigOrb.level = level;
  $('#micBtn').style.setProperty('--lv', String(level));
}
// Le texte s'écrit dans la saisie dès qu'une phrase est transcrite.
function voiceText(text, pending, final) {
  const v = state.voice;
  v.text = text || '';
  v.pending = pending || 0;
  const input = $('#input');
  const sep = v.base && v.text ? (/\n$/.test(v.base) ? '' : ' ') : '';
  input.value = v.base + sep + v.text;
  autosize();
  updateSendState();
  input.setSelectionRange(input.value.length, input.value.length);
  input.scrollTop = input.scrollHeight;
  if (final) { v.base = input.value; voiceReset(); } else renderMic();
}
$('#micBtn').addEventListener('click', toggleVoice);
$('#voiceLine').addEventListener('click', (e) => { if (e.target.closest('#voiceStopBtn')) send({ type: 'voiceStop' }); });

// ------------------------------------------------------------------ rond de particules (WebGL)
// Une boule dense de particules calculées sur le GPU : densité forte au cœur,
// bord flou, rouge à gauche, jaune en haut. Chaque point a une graine
// (direction, rayon, phase). Quatre « modes » se mélangent sans jamais casser
// la silhouette : tourbillon, respiration, houle, pulsation. Réagit au survol et à la voix.
// Composition « par-dessus » (pas additive) : le cœur reste orange au lieu de brûler en blanc.
const ORB_VS = `#version 300 es
in vec4 a_seed;
uniform float u_time, u_level, u_hover, u_aspect, u_size, u_scale, u_dpr, u_spin;
uniform vec4 u_mode;
uniform vec2 u_mouse;
out float v_alpha; out float v_mix; out float v_core; out float v_red;
mat3 rotY(float a){float c=cos(a),s=sin(a);return mat3(c,0.,-s,0.,1.,0.,s,0.,c);}
mat3 rotX(float a){float c=cos(a),s=sin(a);return mat3(1.,0.,0.,0.,c,s,0.,-s,c);}
void main(){
  float th=a_seed.x*6.2831853, ph=acos(2.*a_seed.y-1.);
  vec3 dir=vec3(sin(ph)*cos(th),cos(ph),sin(ph)*sin(th));
  float r=pow(a_seed.z,.42)*.9;
  float t=u_time, ph0=a_seed.w*6.2831853;
  vec3 p=dir*r;
  // Tourbillon : rotation plus rapide au cœur qu'au bord.
  float ang=t*(.25+.9*u_mode.x)*u_spin*(1.2-r*.7);
  vec3 q=rotY(ang)*p;
  // Houle : turbulence douce, proportionnelle au rayon (le cœur reste calme).
  vec3 n=vec3(sin(q.y*4.1+t*.8+ph0),sin(q.z*4.4+t*.95+ph0*1.3),sin(q.x*3.8+t*.7+ph0*.7));
  q+=n*(.025+.05*u_mode.z+.13*u_level)*r;
  // Respiration et pulsation : la boule gonfle, des ondes partent du centre.
  q*=1.+.04*u_mode.y*sin(t*1.7)+.05*u_mode.w*sin(r*13.-t*4.2)*(1.-r)+u_level*.2;
  q=rotX(.35)*q;
  float z=q.z+3.;
  vec2 sp=q.xy*(2.5/z)*u_scale;
  // Survol : petit remous autour du curseur, les points s'écartent un peu et s'éclairent.
  vec2 d=sp-u_mouse; float dl=length(d);
  float infl=u_hover*exp(-dl*dl*11.);
  sp+=d/(dl+1e-4)*infl*.06+vec2(-d.y,d.x)*infl*.14;
  gl_Position=vec4(sp.x/u_aspect,sp.y,0.,1.);
  float depth=clamp((q.z+1.)/2.,0.,1.);
  gl_PointSize=u_size*u_dpr*(.7+.6*(1.-depth));
  v_alpha=smoothstep(.97,.55,r)*(.6+.4*(1.-depth))*(1.+infl*.8);
  v_mix=clamp(.35+sp.y*1.15+.12*sin(th*2.+t*.4),0.,1.);
  v_red=clamp(-sp.x*1.25-.05+.1*sin(ph*3.+t*.5),0.,1.);
  v_core=1.-r;
}`;
const ORB_FS = `#version 300 es
precision mediump float;
in float v_alpha; in float v_mix; in float v_core; in float v_red;
uniform vec3 u_c1,u_c2,u_c3,u_c4;
uniform float u_bright;
out vec4 o;
void main(){
  vec2 c=gl_PointCoord-.5; float d=dot(c,c);
  if(d>.25) discard;
  float f=exp(-d*12.);
  vec3 col=mix(u_c1,u_c2,smoothstep(.45,1.,v_mix));
  col=mix(col,u_c4,smoothstep(.1,.75,v_red)*.9);
  col=mix(col,u_c3,smoothstep(.62,1.,v_core)*.45);
  float a=clamp(f*v_alpha*u_bright,0.,1.);
  // Un peu d'émission en plus de la couverture : la boule « éclaire » au lieu de seulement couvrir.
  o=vec4(col*a*1.35,a);
}`;
// Logo en particules : chaque point a une position d'origine dans le logo
// (moitié Claude + moitié OpenAI pour le grand, logo de l'agent pour les petits).
// Mêmes modes que la boule : tourbillon, respiration, houle, pulsation, plus une poussière qui orbite.
const LOGO_VS = `#version 300 es
in vec4 a_seed;
uniform float u_time, u_level, u_hover, u_aspect, u_size, u_scale, u_dpr, u_spin, u_side;
uniform vec3 u_cool;
uniform vec4 u_mode;
uniform vec2 u_mouse;
uniform vec3 u_c1,u_c2,u_c3,u_c4;
out vec3 v_col; out float v_alpha;
mat2 rot(float a){float c=cos(a),s=sin(a);return mat2(c,s,-s,c);}
void main(){
  vec2 h=a_seed.xy; float z=a_seed.z, ph=a_seed.w*6.2831853, t=u_time;
  bool dust=z>.9;
  float r=length(h);
  vec2 p=h;
  if(dust) p=rot(t*(.05+.1*fract(z*37.))*u_spin)*p;
  p=rot(.16*u_mode.x*sin(t*.9+r*3.5)*u_spin)*p;
  p*=1.+.025*u_mode.y*sin(t*1.6)+u_level*.1;
  p+=vec2(sin(h.y*9.+t*1.3+ph),cos(h.x*8.+t*1.1+ph))*(.004+.018*u_mode.z+.045*u_level);
  p+=(r>1e-3?h/r:vec2(0.))*.035*u_mode.w*sin(r*10.-t*4.)*smoothstep(0.,.3,r);
  float yaw=.22*sin(t*.35);
  float depth=p.x*sin(yaw)+(z-.45)*.12;
  p.x*=cos(yaw);
  vec2 sp=p*u_scale*(1.+depth*.15);
  vec2 d=sp-u_mouse; float dl=length(d);
  float infl=u_hover*exp(-dl*dl*14.);
  sp+=d/(dl+1e-4)*infl*.09+vec2(-d.y,d.x)*infl*.1;
  gl_Position=vec4(sp.x/u_aspect,sp.y,0.,1.);
  gl_PointSize=u_size*u_dpr*(dust?.8:1.)*(1.+depth*.3);
  v_alpha=(dust?.22:1.)*(1.+infl*.6);
  float side=u_side<0.?smoothstep(-.04,.04,h.x):u_side;
  vec3 warm=mix(u_c1,u_c2,smoothstep(.0,.9,h.y+.15));
  warm=mix(warm,u_c4,smoothstep(.2,.9,-h.x)*.85);
  vec3 cool=mix(u_cool,mix(u_cool,vec3(.55,.6,.7),.35),smoothstep(.3,1.,r));
  v_col=mix(warm,cool,side);
  v_col=mix(v_col,u_c3,.15*(1.-smoothstep(0.,.35,r))*(1.-side));
}`;
const LOGO_FS = `#version 300 es
precision mediump float;
in vec3 v_col; in float v_alpha;
uniform float u_bright;
out vec4 o;
void main(){
  vec2 c=gl_PointCoord-.5; float d=dot(c,c);
  if(d>.25) discard;
  float a=clamp(exp(-d*10.)*v_alpha*u_bright,0.,1.);
  o=vec4(v_col*a*1.3,a);
}`;
// Points d'un logo : 'duo' = moitié gauche de Claude + moitié droite d'OpenAI.
const markCache = new Map();
function markSeeds(kind, n, dust = 0.05) {
  const key = `${kind}:${n}`;
  if (markCache.has(key)) return markCache.get(key);
  const R = 360, cv = document.createElement('canvas');
  cv.width = cv.height = R;
  const g = cv.getContext('2d', { willReadFrequently: true });
  const pd = (id) => new Path2D(document.querySelector(`#${id} path`).getAttribute('d'));
  g.scale(R / 24, R / 24);
  if (kind === 'duo') {
    g.save(); g.beginPath(); g.rect(0, 0, 11.7, 24); g.clip(); g.fill(pd('i-logo-claude')); g.restore();
    g.save(); g.beginPath(); g.rect(12.3, 0, 11.7, 24); g.clip(); g.fill(pd('i-logo-openai')); g.restore();
  } else g.fill(pd(kind === 'codex' ? 'i-logo-openai' : 'i-logo-claude'));
  const data = g.getImageData(0, 0, R, R).data, px = [];
  for (let i = 0; i < R * R; i++) if (data[i * 4 + 3] > 127) px.push(i);
  const out = new Float32Array(n * 4);
  for (let k = 0; k < n; k++) {
    let x, y, z;
    if (Math.random() < dust || !px.length) {
      const a = Math.random() * 6.2832, r = 0.35 + Math.sqrt(Math.random()) * 0.75;
      x = Math.cos(a) * r; y = Math.sin(a) * r; z = 0.9 + Math.random() * 0.1;
    } else {
      const i = px[(Math.random() * px.length) | 0];
      x = ((i % R) + Math.random()) / R * 2 - 1; y = -((((i / R) | 0) + Math.random()) / R * 2 - 1); z = Math.random() * 0.9;
    }
    out[k * 4] = x * 0.82; out[k * 4 + 1] = y * 0.82; out[k * 4 + 2] = z; out[k * 4 + 3] = Math.random();
  }
  markCache.set(key, out);
  return out;
}
const hex3 = (h) => [1, 3, 5].map((i) => parseInt(h.slice(i, i + 2), 16) / 255);
const ORB_PALETTES = {
  duo: ['#ff6a1a', '#ffbe38', '#ffe0c0', '#ff3046'],     // cœur orange, jaune en haut, rouge à gauche
  claude: ['#ff6a1a', '#ffa640', '#ffdcbc', '#ff3a2a'],
  codex: ['#e4eaf3', '#ffffff', '#ffffff', '#b4c2d6'],
};
const orbs = new Set();
let orbRaf = 0;
const reducedMotion = matchMedia('(prefers-reduced-motion: reduce)');

class Orb {
  constructor(canvas, { count, palette, shape = 'ball', size = 1.6, bright = 0.1, scale = 1, random = false, modes = [0.4, 1, 0.3, 0] }) {
    this.shape = shape;
    this.side = shape === 'duo' ? -1 : shape === 'codex' ? 1 : 0;
    this.canvas = canvas;
    this.count = count;
    this.size = size;
    this.bright = bright;
    this.scale = scale;
    this.random = random;
    this.mode = [...modes];
    this.target = [...modes];
    this.base = [...modes];
    this.level = 0;
    this.lv = 0;
    this.hover = 0;
    this.hoverTarget = 0;
    this.mouse = [0, 0];
    this.t = Math.random() * 100;
    this.nextSwitch = 0;
    this.spin = 1;
    this.brightMul = 1;
    const gl = canvas.getContext('webgl2', { premultipliedAlpha: true, alpha: true, antialias: false, powerPreference: 'high-performance' });
    this.gl = gl;
    if (!gl) { canvas.classList.add('orb-fallback'); return; }
    const sh = (type, src) => { const s = gl.createShader(type); gl.shaderSource(s, src); gl.compileShader(s); return s; };
    const prog = gl.createProgram();
    const logo = shape !== 'ball';
    gl.attachShader(prog, sh(gl.VERTEX_SHADER, logo ? LOGO_VS : ORB_VS));
    gl.attachShader(prog, sh(gl.FRAGMENT_SHADER, logo ? LOGO_FS : ORB_FS));
    gl.linkProgram(prog);
    if (!gl.getProgramParameter(prog, gl.LINK_STATUS)) { this.gl = null; canvas.classList.add('orb-fallback'); return; }
    this.prog = prog;
    let seeds;
    if (logo) seeds = markSeeds(shape, count);
    else { seeds = new Float32Array(count * 4); for (let i = 0; i < seeds.length; i++) seeds[i] = Math.random(); }
    this.vao = gl.createVertexArray();
    gl.bindVertexArray(this.vao);
    const buf = gl.createBuffer();
    gl.bindBuffer(gl.ARRAY_BUFFER, buf);
    gl.bufferData(gl.ARRAY_BUFFER, seeds, gl.STATIC_DRAW);
    const loc = gl.getAttribLocation(prog, 'a_seed');
    gl.enableVertexAttribArray(loc);
    gl.vertexAttribPointer(loc, 4, gl.FLOAT, false, 0, 0);
    this.u = {};
    for (const n of ['u_time', 'u_level', 'u_hover', 'u_aspect', 'u_size', 'u_scale', 'u_dpr', 'u_spin', 'u_mode', 'u_mouse', 'u_c1', 'u_c2', 'u_c3', 'u_c4', 'u_bright', 'u_side', 'u_cool'])
      this.u[n] = gl.getUniformLocation(prog, n);
    this.setPalette(palette);
    canvas.addEventListener('pointermove', (e) => {
      const r = canvas.getBoundingClientRect();
      const aspect = r.width / r.height;
      this.mouse = [((e.clientX - r.left) / r.width * 2 - 1) * aspect, -((e.clientY - r.top) / r.height * 2 - 1)];
      this.hoverTarget = 1;
    });
    canvas.addEventListener('pointerleave', () => { this.hoverTarget = 0; });
    orbs.add(this);
    startOrbLoop();
  }
  setPalette(name) {
    this.palette = (ORB_PALETTES[name] || ORB_PALETTES.duo).map(hex3);
    // Côté Codex : blanc sur fond sombre, encre sur fond clair (--orb-cool).
    this.cool = hex3(getComputedStyle(document.documentElement).getPropertyValue('--orb-cool').trim() || '#ffffff');
  }
  destroy() {
    orbs.delete(this);
    if (this.gl) { const ext = this.gl.getExtension('WEBGL_lose_context'); if (ext) ext.loseContext(); }
    this.gl = null;
  }
  frame(dt) {
    const gl = this.gl;
    if (!gl || !this.canvas.isConnected) return;
    const w = this.canvas.clientWidth, h = this.canvas.clientHeight;
    if (!w || !h || this.canvas.closest('[hidden]')) return;
    const dpr = Math.min(2, window.devicePixelRatio || 1);
    if (this.canvas.width !== Math.round(w * dpr) || this.canvas.height !== Math.round(h * dpr)) {
      this.canvas.width = Math.round(w * dpr);
      this.canvas.height = Math.round(h * dpr);
    }
    const slow = reducedMotion.matches ? 0.35 : 1;
    this.t += dt * slow;
    // Animations aléatoires (réflexion) : nouveau mélange de modes toutes les 2 à 4 s.
    if (this.random && this.t > this.nextSwitch) {
      this.nextSwitch = this.t + 2 + Math.random() * 2;
      const pick = Math.floor(Math.random() * 4);
      this.target = [0.3, 0.4, 0.3, 0.2].map((v, i) => (i === pick ? 1.4 : v * Math.random()));
      this.spin = (Math.random() < 0.5 ? -1 : 1) * (0.6 + Math.random() * 1.6);
    } else if (!this.random) {
      // Survol : tourbillon et houle ; voix : respiration, houle et pulsation selon le niveau.
      this.target = [this.base[0] + this.hover * 0.8, this.base[1] + this.lv * 1.5, this.base[2] + this.hover * 0.6 + this.lv * 1.5, this.base[3] + this.lv];
    }
    const k = 1 - Math.exp(-dt * 2.2);
    for (let i = 0; i < 4; i++) this.mode[i] += (this.target[i] - this.mode[i]) * k;
    this.hover += (this.hoverTarget - this.hover) * (1 - Math.exp(-dt * 5));
    this.lv += (this.level - this.lv) * (1 - Math.exp(-dt * (this.level > this.lv ? 18 : 6)));
    gl.viewport(0, 0, this.canvas.width, this.canvas.height);
    gl.clearColor(0, 0, 0, 0);
    gl.clear(gl.COLOR_BUFFER_BIT);
    gl.enable(gl.BLEND);
    gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
    gl.useProgram(this.prog);
    gl.bindVertexArray(this.vao);
    const u = this.u;
    gl.uniform1f(u.u_time, this.t);
    gl.uniform1f(u.u_level, this.lv);
    gl.uniform1f(u.u_hover, this.hover);
    gl.uniform1f(u.u_aspect, this.canvas.width / this.canvas.height);
    gl.uniform1f(u.u_size, this.size);
    gl.uniform1f(u.u_scale, this.scale);
    gl.uniform1f(u.u_dpr, dpr);
    gl.uniform1f(u.u_spin, this.spin);
    gl.uniform1f(u.u_bright, this.bright * this.brightMul * (1 + this.lv * 0.4));
    gl.uniform4fv(u.u_mode, this.mode);
    if (u.u_side) gl.uniform1f(u.u_side, this.side);
    if (u.u_cool) gl.uniform3fv(u.u_cool, this.cool);
    gl.uniform2fv(u.u_mouse, this.mouse);
    gl.uniform3fv(u.u_c1, this.palette[0]);
    gl.uniform3fv(u.u_c2, this.palette[1]);
    gl.uniform3fv(u.u_c3, this.palette[2]);
    gl.uniform3fv(u.u_c4, this.palette[3]);
    gl.drawArrays(gl.POINTS, 0, this.count);
  }
}
let lastOrbT = 0;
function startOrbLoop() {
  if (orbRaf) return;
  const loop = (now) => {
    const dt = Math.min(0.05, lastOrbT ? (now - lastOrbT) / 1000 : 0.016);
    lastOrbT = now;
    if (!document.hidden) for (const o of orbs) o.frame(dt);
    orbRaf = orbs.size ? requestAnimationFrame(loop) : 0;
    if (!orbRaf) lastOrbT = 0;
  };
  orbRaf = requestAnimationFrame(loop);
}

let bigOrb = null;
function renderOrbStage() {
  const stage = $('#orbStage');
  const empty = !state.current || !state.current.messages.length;
  const voice = state.voice.state !== 'idle';
  const show = empty && voice;
  stage.hidden = !show;
  if (show && !bigOrb) {
    bigOrb = new Orb($('#orbCanvas'), { count: 140000, palette: 'duo', shape: 'duo', size: 2.2, bright: 0.38, scale: 0.78 });
  } else if (!show && bigOrb) { bigOrb.destroy(); bigOrb = null; }
  renderEmpty();
}

// Écran d'accueil : la boucle en une phrase, le dossier où les agents vont écrire, trois exemples.
function renderEmpty() {
  const box = $('#emptyState');
  const empty = !state.current || !state.current.messages.length;
  box.hidden = !empty || state.voice.state !== 'idle';
  if (box.hidden) return;
  const s = settings(), arch = s.planner || 'claude', dev = other(arch);
  $('#emptyLoop').innerHTML = `<span class="who ${arch}">${brand(arch)}${AGENTS[arch]}</span>${L(' planifie et relit, ', ' plans and reviews, ')}` +
    `<span class="who ${dev}">${brand(dev)}${AGENTS[dev]}</span>${L(' écrit le code. Ils bouclent jusqu\'à l\'approbation.', ' writes the code. They loop until it is approved.')}`;
  const f = $('#emptyFolder');
  f.classList.toggle('missing', !s.workspace);
  f.innerHTML = s.workspace
    ? `${icon('folder')}<span>${L('Les agents travailleront dans', 'The agents will work in')} <strong data-tip="${esc(s.workspace)}">${esc(folderName(s.workspace))}</strong></span><button type="button" class="link-btn" data-empty="folder">${L('Changer', 'Change')}</button>`
    : `${icon('folder')}<span>${L('Aucun dossier de projet choisi', 'No project folder chosen')}</span><button type="button" class="link-btn" data-empty="folder">${L('Choisir', 'Choose')}</button>`;
}
$('#emptyState').addEventListener('click', (e) => {
  if (e.target.closest('[data-empty="folder"]')) { send({ type: 'pickFolder', current: settings().workspace || '' }); return; }
  const ex = e.target.closest('[data-example]');
  if (ex) restoreDraft(ex.dataset.example);
});

// Temps écoulé dans la phase en cours (bandeau d'étapes).
function tickElapsed() {
  const out = $('#stepperTime');
  const id = state.current && state.current.id;
  const t0 = id && state.phaseStart[id];
  out.textContent = t0 && !$('#stepper').hidden ? fmtDur(Date.now() - t0) : '';
}
setInterval(tickElapsed, 1000);

// Petit rond à côté d'un agent qui réfléchit : orange pour Claude, blanc pour Codex.
function thinkingOrb(w, agent, on) {
  const av = w.querySelector('.avatar');
  if (!av) return;
  if (on && !w._orb) {
    const c = document.createElement('canvas');
    c.className = 'avatar-orb';
    av.classList.add('has-orb');
    av.appendChild(c);
    w._orb = new Orb(c, { count: 9000, palette: agent, shape: agent, size: 1.3, bright: 0.6, scale: 0.5, random: true });
  } else if (!on && w._orb) {
    w._orb.destroy();
    w._orb = null;
    const c = av.querySelector('.avatar-orb');
    if (c) c.remove();
    av.classList.remove('has-orb');
  }
}

// ------------------------------------------------------------------ backend de démonstration
// Utilisé seulement hors de l'application (aperçu dans un navigateur).
let mockVoice = [];
const mock = (() => {
  const now = Date.now();
  const sampleConv = {
    context: { claude: { used: 43000, window: 1000000 }, codex: { used: 61000, window: 258400 } },
    id: 'demo1', title: 'Ajouter un cache LRU au client HTTP', created: now - 36e5, updated: now - 6e5,
    settings: { workspace: 'C:\\Users\\vous\\projets\\api-client', planner: 'claude', claudeModel: 'opus', claudeEffort: 'high', codexModel: 'gpt-6.3-astra', codexEffort: '', maxRounds: 3 },
    messages: [
      { id: 'u1', from: 'user', parts: [{ t: 'text', text: 'Ajoute un cache LRU (100 entrées, TTL 5 min) aux requêtes GET du client HTTP, avec des tests.' }], ts: now - 36e5 },
      { id: 'a1', from: 'claude', role: 'architect', phase: 'plan', round: 0, model: 'opus', ts: now - 359e4, ended: now - 352e4, usage: { output_tokens: 1840 },
        parts: [
          { t: 'tool', id: 't1', name: 'Fichiers', detail: 'src/**/*.ts', status: 'ok', output: 'src/client.ts\nsrc/http.ts\nsrc/index.ts' },
          { t: 'tool', id: 't2', name: 'Lecture', detail: 'src/client.ts', status: 'ok', output: '' },
          { t: 'tool', id: 't3', name: 'Commande', detail: 'git log --oneline -5', status: 'ok', output: 'a1b2c3d fix: retry on 503\n9f8e7d6 feat: client de base' },
          { t: 'text', text: '## Plan d\'implémentation\n\n**Objectif** : mettre en cache les réponses `GET` réussies, 100 entrées max, expiration après 5 minutes.\n\n1. Créer `src/cache/lru.ts` : classe `LruCache<K, V>` basée sur `Map` (ordre d\'insertion = ordre d\'usage).\n2. Dans `src/client.ts`, envelopper `get()` :\n   - clé = méthode + URL normalisée + en-têtes `Accept`\n   - ne mettre en cache que les statuts `200`\n3. Ajouter `tests/lru.test.ts` et `tests/client-cache.test.ts`.\n\n### Pièges\n- Ne **jamais** mettre en cache les réponses avec `Cache-Control: no-store`.\n- Cloner le corps de la réponse avant de la stocker.\n\n### Vérification\n```bash\nnpm test\nnpm run build\n```\n\nSTATUT: PLAN_PRET' },
        ] },
      { id: 'a2', from: 'codex', role: 'developer', phase: 'code', round: 0, model: 'gpt-6.3-astra', ts: now - 351e4, ended: now - 33e5, usage: { output_tokens: 5230 },
        parts: [
          { t: 'text', text: 'Je crée le cache puis je l\'intègre au client.\n\n' },
          { t: 'tool', id: 't4', name: 'Modification', detail: '+ src/cache/lru.ts\n~ src/client.ts\n+ tests/lru.test.ts\n+ tests/client-cache.test.ts', status: 'ok', output: '' },
          { t: 'tool', id: 't5', name: 'Commande', detail: 'npm test', status: 'error', output: 'FAIL tests/client-cache.test.ts\n  ● réutilise la réponse en cache\n    expected 1 call, received 2' },
          { t: 'tool', id: 't6', name: 'Modification', detail: '~ src/client.ts', status: 'ok', output: '' },
          { t: 'tool', id: 't7', name: 'Commande', detail: 'npm test', status: 'ok', output: 'Tests: 14 passed, 14 total' },
          { t: 'text', text: '**Compte rendu**\n\n| Fichier | Changement |\n|---|---|\n| `src/cache/lru.ts` | nouvelle classe `LruCache` |\n| `src/client.ts` | cache sur `get()` |\n| `tests/*.test.ts` | 6 nouveaux tests |\n\n`npm test` : 14/14 ✓ — `npm run build` : OK.' },
        ] },
      { id: 'a3', from: 'claude', role: 'architect', phase: 'review', round: 1, model: 'opus', ts: now - 329e4, ended: now - 32e5, usage: { output_tokens: 960 },
        parts: [
          { t: 'tool', id: 't8', name: 'Commande', detail: 'git diff --stat', status: 'ok', output: ' src/cache/lru.ts | 48 +++\n src/client.ts    | 31 ++-' },
          { t: 'text', text: 'Deux problèmes :\n\n1. `src/client.ts:42` — l\'en-tête `Cache-Control: no-store` n\'est pas respecté.\n2. `src/cache/lru.ts:17` — une entrée expirée n\'est pas supprimée lors du `get`, la taille dérive.\n\nVERDICT: CORRECTIONS' },
        ] },
      { id: 's1', from: 'system', tone: 'success', parts: [{ t: 'text', text: 'Travail approuvé par Claude après 2 revues' }], ts: now - 6e5 },
    ],
  };
  const convs = [
    { id: 'demo1', title: sampleConv.title, updated: now - 6e5, workspace: sampleConv.settings.workspace },
    { id: 'demo2', title: 'Migration vers Vite', updated: now - 864e5 - 1e6, workspace: 'C:\\projets\\dashboard' },
    { id: 'demo3', title: 'Corriger la fuite mémoire du worker', updated: now - 3 * 864e5, workspace: 'C:\\projets\\queue' },
  ];
  const failChecks = new URLSearchParams(location.search).has('checks');
  const checks = {
    type: 'checks', ready: !failChecks, claude: { plan: 'pro' }, codex: { plan: 'plus' },
    items: failChecks ? [
      { id: 'node', label: 'Node.js', status: 'ok', detail: 'v26.15.0' },
      { id: 'claude', label: 'Claude Code', status: 'ok', detail: '2.1.346 (Claude Code)' },
      { id: 'claude_auth', label: 'Compte Claude', status: 'ok', detail: 'Claude Pro' },
      { id: 'codex', label: 'Codex CLI', status: 'error', detail: 'Non installé', fix: { kind: 'install', label: 'Installer Codex' } },
      { id: 'codex_auth', label: 'Compte ChatGPT', status: 'error', detail: 'Installez d\'abord Codex' },
    ] : [
      { id: 'node', label: 'Node.js', status: 'ok', detail: 'v26.15.0' },
      { id: 'claude', label: 'Claude Code', status: 'ok', detail: '2.1.346 (Claude Code)' },
      { id: 'claude_auth', label: 'Compte Claude', status: 'ok', detail: 'Claude Pro' },
      { id: 'codex', label: 'Codex CLI', status: 'ok', detail: 'codex-cli 0.177.4' },
      { id: 'codex_auth', label: 'Compte ChatGPT', status: 'ok', detail: 'ChatGPT Plus' },
    ],
  };
  const models = {
    type: 'models',
    claude: [{ id: '', label: 'Par défaut' }, { id: 'opus', label: 'Opus 5.5' }, { id: 'sonnet', label: 'Sonnet 5.5' }, { id: 'fable', label: 'Fable 5.2' }, { id: 'haiku', label: 'Haiku 5.5' }],
    claudeEfforts: ['low', 'medium', 'high', 'xhigh', 'max'],
    codex: [{ id: '', label: 'Par défaut' }, { id: 'gpt-6.3-astra', label: 'GPT-6.3-Astra', efforts: ['low', 'medium', 'high', 'xhigh'] }, { id: 'gpt-6.2-sol', label: 'GPT-6.2-Sol', efforts: ['low', 'medium', 'high'] }],
    codexEfforts: ['low', 'medium', 'high', 'xhigh'],
  };
  // --- Jeux de données de pire cas (break-ui) : ?data=worst | empty | one | many
  const dataset = new URLSearchParams(location.search).get('data') || 'demo';
  const longWs = 'C:\\Users\\aleksandra.wisniewska-kowalczyk\\OneDrive - Northwind Industries Holdings\\Documents\\projets\\infrastructure-terraform-modules-v2';
  const longCmd = 'npx --yes @northwind/infrastructure-cli@latest deploy --environment=production-eu-west-3 --config=C:\\Users\\aleksandra.wisniewska-kowalczyk\\OneDrive - Northwind Industries Holdings\\deploy.config.json --verbose --no-color';
  const worstConv = {
    id: 'w1', title: 'Refactoriser l\'authentification OAuth2 + PKCE pour les clie…', created: now - 5e6, updated: now - 1e3,
    settings: { workspace: longWs, planner: 'codex', claudeModel: 'claude-fable-5-2-20261201-experimental-preview', claudeEffort: 'max', codexModel: 'gpt-6.3-astra', codexEffort: 'xhigh', maxRounds: 10 },
    messages: [
      { id: 'wu1', from: 'user', parts: [{ t: 'text', text: 'Corrige https://github.com/northwind-industries-holdings/infrastructure-terraform-modules/pull/1284/files#diff-9f8e7d6c5b4a3f2e1d0c9b8a7f6e5d4c3b2a1f0e9d8c7b6a5 et C:\\Users\\aleksandra.wisniewska-kowalczyk\\OneDrive-NorthwindIndustriesHoldings\\Documents\\infrastructure-terraform-modules-v2\\modules\\networking\\vpc\\main.tf' }], ts: now - 5e6 },
      { id: 'wa1', from: 'codex', role: 'architect', phase: 'review', round: 10, model: 'gpt-6.3-astra', ts: now - 4e6, ended: now - 4e6 + 400, usage: { output_tokens: 1 },
        parts: [
          { t: 'tool', id: 'wt1', name: 'Commande', detail: longCmd, status: 'error', output: ('Error: ENOENT: no such file or directory, open \'C:\\Users\\aleksandra.wisniewska-kowalczyk\\deploy.config.json\'\n    at Object.openSync (node:fs:603:3)\n').repeat(30) },
          { t: 'text', text: '# Analyse_de_la_configuration_terraform_du_module_networking_vpc_principal\n\nLe fichier `C:\\Users\\aleksandra.wisniewska-kowalczyk\\OneDrive-NorthwindIndustriesHoldings\\modules\\networking\\vpc\\variables.tf` est introuvable.\n\n| Ressource | Statut | Chemin |\n|---|---|---|\n| aws_vpc.main_production_eu_west_3_primary_network | ❌ | modules/networking/vpc/main.tf:1284 |\n\nVERDICT: CORRECTIONS' },
        ] },
      { id: 'wa2', from: 'claude', role: 'developer', phase: 'fix', round: 10, model: 'claude-fable-5-2-20261201-experimental-preview', ts: now - 3e6, ended: now - 3e6 + 3725000,
        error: 'Claude Code a renvoyé une erreur : ' + 'API Error: 529 {"type":"error","error":{"type":"overloaded_error","message":"Overloaded"},"request_id":"req_011CYxZ9aBcDeFgHiJkLmNoPqRsTuVwXyZ0123456789"}',
        parts: [{ t: 'tool', id: 'wt2', name: 'Modification', detail: '~ modules/networking/vpc/main.tf', status: 'ok', output: '' }] },
      { id: 'ws1', from: 'system', tone: 'warn', parts: [{ t: 'text', text: 'Limite de 10 cycles de revue atteinte sans approbation. Les remarques de l\'architecte sont ci-dessus : envoyez un message pour continuer.' }], ts: now },
    ],
  };
  const worstConvs = [
    { id: 'w1', title: worstConv.title, updated: now - 1e3, workspace: longWs },
    { id: 'w2', title: 'https://github.com/northwind-industries-holdings/infrastructure-terraform-modules/pull/1284', updated: now - 2e3, workspace: 'C:\\' },
    { id: 'w3', title: 'x', updated: now - 3e3, workspace: '' },
    { id: 'w4', title: '🚀 Déploiement — Łódź / Kraków (Wiśniewska-Kowalczyk)', updated: now - 4e3, workspace: 'D:\\a' },
  ];
  if (dataset === 'worst') {
    convs.splice(0, convs.length, ...worstConvs);
    Object.assign(sampleConv, worstConv);
    if (failChecks) checks.items = [
      { id: 'node', label: 'Node.js', status: 'ok', detail: 'v26.15.0' },
      { id: 'claude', label: 'Claude Code', status: 'warn', detail: 'Installé, version illisible' },
      { id: 'claude_auth', label: 'Compte Claude', status: 'error', detail: 'Connecté par clé API (apiKeyHelper) : Clodex exige un abonnement Claude Pro ou Max. C:\\Users\\aleksandra.wisniewska-kowalczyk\\.claude\\settings.json', fix: { kind: 'login', label: 'Se connecter avec claude.ai' } },
      { id: 'codex', label: 'Codex CLI', status: 'ok', detail: 'codex-cli 0.177.4' },
      { id: 'codex_auth', label: 'Compte ChatGPT', status: 'error', detail: 'Forfait Gratuit : ChatGPT Plus ou supérieur requis', fix: { kind: 'login', label: 'Changer de compte' } },
    ];
    if (failChecks) checks.ready = false;
  } else if (dataset === 'empty') {
    convs.splice(0);
  } else if (dataset === 'one') {
    convs.splice(1);
    sampleConv.messages = sampleConv.messages.slice(0, 1).concat([{ id: 'o1', from: 'codex', role: 'developer', phase: 'code', round: 0, ts: now - 1e3, ended: now, usage: { output_tokens: 1 },
      parts: [{ t: 'tool', id: 'o2', name: 'Modification', detail: '~ src/a.ts', status: 'error', output: '' }, { t: 'text', text: 'Fait.' }] }]);
  } else if (dataset === 'many') {
    convs.splice(0, convs.length, ...Array.from({ length: 1000 }, (_, i) => ({ id: 'm' + i, title: `Conversation n°${i + 1}`, updated: now - i * 36e5, workspace: 'C:\\projets\\p' + i })));
    convs[0].id = 'demo1';
    sampleConv.messages[2].parts = Array.from({ length: 300 }, (_, i) => ({ t: 'tool', id: 'mt' + i, name: i % 3 ? 'Lecture' : 'Commande', detail: `src/module_${i}.ts`, status: 'ok', output: '' }));
  }
  if (!host && !new URLSearchParams(location.search).has('clean')) {
    // Sélecteur de jeu de données : uniquement dans l'aperçu navigateur.
    const bar = document.createElement('div');
    bar.style.cssText = 'position:fixed;left:50%;bottom:6px;transform:translateX(-50%);z-index:99;display:flex;gap:2px;padding:2px;background:#d4d4d8;border-radius:8px;font:12px system-ui;';
    for (const [k, l] of [['demo', 'Démo'], ['worst', 'Pire cas'], ['empty', 'Vide'], ['one', 'Un'], ['many', '1 000']]) {
      const b = document.createElement('a');
      b.textContent = l; b.href = `?data=${k}`;
      b.style.cssText = `padding:3px 9px;border-radius:6px;color:#111;text-decoration:none;${k === dataset ? 'background:#fff;' : ''}`;
      bar.appendChild(b);
    }
    document.body.appendChild(bar);
  }

  const emit = (m, delay = 0) => setTimeout(() => handle(JSON.parse(JSON.stringify(m))), delay);
  return {
    receive(msg) {
      if (msg.type === 'ready') {
        emit({ type: 'boot', defaults: sampleConv.settings });
        emit({ type: 'conversations', list: convs, running: [] });
        emit({ type: 'checking' });
        emit(checks, 700);
        emit(models, 300);
        const now = Math.floor(Date.now() / 1000);
        emit({ type: 'limits', limits: {
          claude: { defaultModel: 'claude-opus-5-5', updated: Date.now(), windows: [
            { id: 'session', label: 'Session (5 h)', usedPercent: 38, resetsAt: now + 2 * 3600 + 1200 },
            { id: 'week', label: 'Semaine', usedPercent: 19, resetsAt: now + 4 * 86400 } ] },
          codex: { plan: 'plus', updated: Date.now(), windows: [
            { id: 'session', label: 'Session (5 h)', usedPercent: 4, resetsAt: now + 3 * 3600 },
            { id: 'week', label: 'Semaine', usedPercent: 16, resetsAt: now + 6 * 86400 } ] } } }, 400);
        emit({ type: 'commands', commands: {
          claude: ['compact', 'context', 'usage', 'init', 'code-review', 'security-review', 'simplify', 'verify', 'review-animations', 'break-ui', 'emil-design-eng']
            .map((n) => ({ name: n, insert: '/' + n, desc: { compact: 'Résume la conversation pour libérer du contexte', context: 'Montre ce qui occupe le contexte', usage: 'Affiche vos limites d\'utilisation', init: 'Crée un CLAUDE.md qui décrit le projet', 'code-review': 'Revue du diff en cours', 'security-review': 'Revue de sécurité des changements', simplify: 'Simplifie le code modifié', verify: 'Vérifie que le travail fonctionne' }[n] || 'Skill installée' })),
          codex: [{ name: 'review', insert: '/review', desc: 'Revue de code des changements en cours' }, { name: 'init', insert: '/init', desc: 'Crée un AGENTS.md qui décrit le projet' },
            { name: 'compact', insert: '/compact', desc: 'Repart d\'une session neuve avec un résumé' }, { name: 'documents', insert: '$documents', desc: 'Create and edit Word and Google Docs files' }, { name: 'pdf', insert: '$pdf', desc: 'Read, create, render, and verify PDF files' }] } }, 450);
        emit({ type: 'voiceStatus', status: { installed: true } }, 200);
        if (dataset !== 'empty') emit({ type: 'conversation', conv: sampleConv, running: false }, 900);
        // Paramètres d'aperçu : &top (haut du fil) et &open (outils dépliés).
        const q = new URLSearchParams(location.search);
        if (q.has('open')) setTimeout(() => { document.querySelectorAll('.tools').forEach((t) => state.groupOpen.set(t.dataset.key, true)); document.querySelectorAll('.tool').forEach((t) => state.openTools.add(t.dataset.tool)); renderThread(); }, 1000);
        if (q.has('top')) setTimeout(() => { threadEl.scrollTop = 0; }, 1100);
        if (q.has('send')) setTimeout(() => { $('#input').value = 'Ajoute un cache'; submit(); }, 1100);
        if (q.has('collapsed')) $('.app').classList.add('collapsed');
        if (q.has('search')) { $('#convSearch').value = q.get('search'); renderConvList(); }
        if (q.has('voice')) setTimeout(toggleVoice, 1100);
        if (q.has('slash')) setTimeout(() => { $('#input').value = q.get('slash') === '1' ? '/' : '/' + q.get('slash'); $('#input').focus(); updateSlash(); }, 1100);
        if (q.has('microtest')) setTimeout(async () => {
          // Test des micro-animations (aperçu seulement) : résultats écrits dans #microtest.
          const out = [], wait = (ms) => new Promise((r) => setTimeout(r, ms)), log = (k, v) => out.push(`${k}: ${v}`);
          const anims = (n) => n.getAnimations().map((x) => x.transitionProperty || x.animationName || 'waapi').join(',') || 'aucune';
          const box = document.querySelector('.tools:not(.open)');
          if (box) {
            const body = box.querySelector('.tools-body');
            box.querySelector('.tools-head').click();
            log('04 ouverture : animations', anims(body));
            await wait(120); log('04 hauteur à 120 ms', getComputedStyle(body).gridTemplateRows);
            const rows = () => body.getAnimations().find((x) => x.transitionProperty === 'grid-template-rows');
            const t1 = rows();
            box.querySelector('.tools-head').click();
            const t2 = rows();
            await wait(60); log('12 hauteur 60 ms après le changement d\'avis', getComputedStyle(body).gridTemplateRows);
            log('12 refermé en plein mouvement : nouvelle transition qui repart de l\'état actuel', t2 && t1 !== t2 ? 'oui' : 'non');
          }
          const sp = document.createElement('span'); document.body.appendChild(sp);
          const seen = new Set(); new MutationObserver(() => seen.add(sp.textContent)).observe(sp, { childList: true, characterData: true, subtree: true });
          countTo(sp, 10, 90); await wait(900); log('03 compteur 10→90 : valeurs affichées', [...seen].join(' ')); sp.remove();
          const stopB = $('#stopBtn');
          const items = document.querySelectorAll('#convList .conv-item');
          const victim = items[1], vid = victim && victim.dataset.id;
          if (victim) {
            deleteWithUndo(victim, vid);
            log('13 départ de la ligne : animations', anims(victim));
            await wait(120); log('13 ligne à 120 ms : opacité / hauteur', `${Number(getComputedStyle(victim).opacity).toFixed(2)} / ${getComputedStyle(victim).height}`);
            await wait(400); log('13 ligne retirée', !document.querySelector(`#convList .conv-item[data-id="${vid}"]`));
            log('13 toast', $('#toast').hidden ? 'caché' : $('#toast').textContent);
            $('#toast .toast-action').click();
            await wait(80); const back = document.querySelector(`#convList .conv-item[data-id="${vid}"]`);
            log('13 revenue à sa place (index)', back ? [...document.querySelectorAll('#convList .conv-item')].indexOf(back) : 'non');
            log('13 en attente de suppression', pendingDelete.size);
          }
          $('#input').value = 'Test'; submit();
          await wait(1500);
          const ind = $('#stepper .step-ind'), act = $('#stepper li.active');
          log('02 indicateur', ind && act ? `${ind.style.width} / ${ind.style.transform} (étape ${act.textContent})` : 'absent');
          log('07 bouton arrêter : icône animée', stopB.hidden ? 'caché' : 'visible');
          const pil = $('#stepper li:nth-child(3)');
          state.phase[state.current.id] = { phase: 'code', label: 'Codex écrit le code' }; renderStepper();
          log('02 indicateur après passage à Code', `${ind.style.width} / ${ind.style.transform} ; transition : ${anims(ind)}`);
          log('09 libellé : animation d\'entrée', anims($('#stepperLabel')));
          const pre = document.createElement('pre'); pre.id = 'microtest'; pre.textContent = out.join('\n'); pre.style.cssText = 'position:fixed;inset:20px auto auto 20px;z-index:999;background:#fff;color:#000;border:2px solid #000;padding:16px;font:15px/1.5 Consolas,monospace;margin:0'; document.body.appendChild(pre);
        }, 1200);
        if (q.has('menu')) setTimeout(() => { $('#modelBtnClaude').click(); if (q.get('menu') === 'effort') openSubMenu('effort', $('#modelMenu .has-sub')); }, 1100);
        if (q.has('usage')) setTimeout(() => $('#usageBtn').click(), 1100);
        if (q.has('files')) setTimeout(() => send({ type: 'pickFiles' }), 1100);
      } else if (msg.type === 'openConversation') {
        emit({ type: 'conversation', conv: msg.id === 'demo1' ? sampleConv : { ...sampleConv, id: msg.id, title: convs.find((c) => c.id === msg.id).title, messages: [] }, running: false });
      } else if (msg.type === 'voiceStart') {
        emit({ type: 'voiceState', state: 'listening' }, 300);
        const phrases = ['Ajoute un cache au client HTTP,', 'puis écris des tests unitaires', 'pour vérifier les entrées expirées.'];
        let acc = '';
        mockVoice = [];
        for (let i = 0; i < 80; i++) mockVoice.push(setTimeout(() => emit({ type: 'voiceLevel', level: Math.abs(Math.sin(i / 3)) * 0.8 }), 300 + i * 50));
        phrases.forEach((p, i) => mockVoice.push(setTimeout(() => { acc += (acc ? ' ' : '') + p; emit({ type: 'voiceText', text: acc, pending: i < 2 ? 1 : 0 }); }, 1300 + i * 1100)));
      } else if (msg.type === 'voiceStop' || msg.type === 'voiceCancel') {
        mockVoice.forEach(clearTimeout);
        emit({ type: 'voiceFinal', text: msg.type === 'voiceCancel' ? '' : 'Ajoute un cache au client HTTP, puis écris des tests unitaires pour vérifier les entrées expirées.' }, 200);
      } else if (msg.type === 'pickFiles') {
        emit({ type: 'filesPicked', paths: ['C:\\Users\\vous\\projets\\demo\\src\\client.ts', 'C:\\Users\\vous\\projets\\demo\\README.md'] });
      } else if (msg.type === 'pickFolder') {
        emit({ type: 'folderPicked', path: 'C:\\Users\\vous\\projets\\demo' });
      } else if (msg.type === 'send') {
        const id = msg.convId || 'demo1';
        const uid = 'u' + Date.now(), aid = 'a' + Date.now();
        emit({ type: 'runState', convId: id, running: true });
        emit({ type: 'msgAdd', convId: id, msg: { id: uid, from: 'user', parts: [{ t: 'text', text: msg.text }], ts: Date.now() } });
        emit({ type: 'phase', convId: id, phase: 'plan', label: 'Claude prépare le plan' }, 50);
        emit({ type: 'msgAdd', convId: id, msg: { id: aid, from: 'claude', role: 'architect', phase: 'plan', round: 0, model: 'opus', parts: [], ts: Date.now(), streaming: true } }, 100);
        emit({ type: 'msgStatus', convId: id, msgId: aid, status: 'Réflexion…' }, 150);
        emit({ type: 'msgTool', convId: id, msgId: aid, tool: { t: 'tool', id: 'x1', name: 'Recherche', detail: 'TODO dans src', status: 'running' } }, 700);
        emit({ type: 'msgToolEnd', convId: id, msgId: aid, toolId: 'x1', ok: true, output: 'src/a.ts:12: // TODO' }, 1400);
        const words = 'Voici le plan : je commence par analyser les modules concernés, puis je découpe le travail en **trois étapes** simples pour le développeur.'.split(' ');
        words.forEach((w, i) => emit({ type: 'msgText', convId: id, msgId: aid, text: (i ? ' ' : '') + w }, 1500 + i * 60));
        emit({ type: 'msgEnd', convId: id, msg: { id: aid, from: 'claude', role: 'architect', phase: 'plan', round: 0, model: 'opus', ts: Date.now(), ended: Date.now() + 4000, parts: [{ t: 'tool', id: 'x1', name: 'Recherche', detail: 'TODO dans src', status: 'ok', output: 'src/a.ts:12: // TODO' }, { t: 'text', text: words.join(' ') + '\n\nSTATUT: PLAN_PRET' }] } }, 1600 + words.length * 60);
        emit({ type: 'phase', convId: id, phase: 'idle', label: '' }, 1700 + words.length * 60);
        emit({ type: 'runState', convId: id, running: false }, 1700 + words.length * 60);
      }
    },
  };
})();

// ------------------------------------------------------------------ démarrage
renderAll();
openChecks();
send({ type: 'ready' });
