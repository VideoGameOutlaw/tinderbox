'use strict';
// Replays recorded tinderbox traces (see scripts/build.mjs). Nothing here
// runs a shell: every token, tree, field and process event comes from the
// --trace-json output captured at build time.

const PROC = new Set(['fork', 'exec', 'pipe', 'redir', 'wait', 'builtin', 'function', 'exit']);
const CHILD_KEYS = ['condition', 'left', 'right', 'first', 'then', 'body', 'else'];

function h(tag, attrs, ...kids) {
  const el = document.createElement(tag);
  for (const [k, v] of Object.entries(attrs || {})) {
    if (v == null || v === false) continue;
    if (k === 'class') el.className = v;
    else if (k === 'text') el.textContent = v;
    else if (k.startsWith('on')) el.addEventListener(k.slice(2), v);
    else el.setAttribute(k, v === true ? '' : v);
  }
  for (const kid of kids.flat()) if (kid != null) el.append(kid);
  return el;
}

const byId = (id) => document.getElementById(id);
const ms = (t) => `${(t / 1000).toFixed(2)} ms`;

// ---------- model: tie every event to the complete command it serves ----------

function containsType(tree, type) {
  if (!tree || typeof tree !== 'object') return false;
  if (tree.type === type) return true;
  for (const k of CHILD_KEYS) if (containsType(tree[k], type)) return true;
  for (const c of tree.commands || []) if (containsType(c, type)) return true;
  for (const it of tree.items || []) if (containsType(it.body, type)) return true;
  return false;
}

function buildModel(ex) {
  const events = ex.events;
  const groups = [];
  const pending = {};
  const current = {};
  const own = new Array(events.length).fill(null);
  const parentOf = {};
  const forkIndex = {};

  events.forEach((e, i) => {
    if (e.ev === 'tokens') {
      const onlyEnd = e.tokens.every((t) => t.t === 'EOF' || t.t === 'NEWLINE');
      if (onlyEnd && !pending[e.pid]) { own[i] = current[e.pid] || null; return; }
      const g = pending[e.pid] || (pending[e.pid] = { pid: e.pid, t: e.t, tokens: [], tree: null, rows: [] });
      g.tokens.push(...e.tokens);
      own[i] = g;
    } else if (e.ev === 'tree') {
      const g = pending[e.pid] || { pid: e.pid, t: e.t, tokens: [], tree: null, rows: [] };
      delete pending[e.pid];
      g.tree = e.tree;
      g.index = groups.length;
      groups.push(g);
      current[e.pid] = g;
      own[i] = g;
    } else {
      own[i] = current[e.pid] || null;
      if (e.ev === 'fork') { parentOf[e.pid] = e.parent; forkIndex[e.pid] = i; }
    }
  });

  // A child that has parsed nothing of its own works for the command its
  // parent was running: the one active when the parent waited for it, or
  // for a background job the latest `&` command before it appeared.
  const inherited = {};
  const resolve = (i) => own[i] || inheritFor(events[i].pid);
  function inheritFor(pid) {
    if (pid in inherited) return inherited[pid];
    inherited[pid] = null;
    const parent = parentOf[pid];
    if (parent == null) return null;
    let found = null;
    const w = events.findIndex((e) => e.ev === 'wait' && e.pid === parent && e.child === pid);
    if (w >= 0) found = resolve(w);
    if (!found) {
      const f = forkIndex[pid];
      for (let i = f; i >= 0 && !found; i--) {
        const g = own[i];
        if (events[i].pid === parent && events[i].ev === 'tree' && containsType(g.tree, 'async')) found = g;
      }
      if (!found) for (let i = f; i >= 0 && !found; i--) if (events[i].pid === parent) found = resolve(i);
    }
    inherited[pid] = found;
    return found;
  }
  const groupOf = events.map((_, i) => resolve(i));

  // Expansion rows: "expanded" opens a row, "split" and "final" fill it.
  // A lone "final" (assignment value, case word, redirection target) is a row of its own.
  const open = {};
  events.forEach((e, i) => {
    if (e.ev !== 'expand') return;
    const key = e.pid + '\u0000' + e.word;
    let row = open[key];
    if (e.stage === 'expanded' || !row || row[e.stage]) {
      row = { word: e.word, pid: e.pid, group: groupOf[i] };
      if (row.group) row.group.rows.push(row);
      open[key] = row;
    }
    row[e.stage] = e.fields;
    if (e.stage === 'final') delete open[key];
  });

  const steps = [];
  events.forEach((e, i) => { if (PROC.has(e.ev)) steps.push({ e, group: groupOf[i] }); });

  const lanes = [];
  for (const s of steps) if (!lanes.includes(s.e.pid)) lanes.push(s.e.pid);
  const span = {};
  steps.forEach((s, k) => {
    for (const pid of [s.e.pid, s.e.ev === 'wait' ? s.e.child : null]) {
      if (pid == null || !lanes.includes(pid)) continue;
      span[pid] = span[pid] || [k, k];
      span[pid][1] = k;
    }
  });
  if (lanes.length) span[lanes[0]] = [0, steps.length - 1];
  return { groups, steps, lanes, span };
}

// ---------- rendering ----------

function fieldChips(fields) {
  if (!fields) return h('span', { class: 'none', text: '—' });
  if (fields.length === 0) return h('span', { class: 'none', text: 'no fields' });
  return h('span', { class: 'fields' }, fields.map((f) => h('span', { class: 'field', text: f })));
}

function groupLabel(g, ex) {
  const who = g.pid === 'shell' ? '' : ` · ${g.pid} (pid ${ex.pids[g.pid]})`;
  return `Command ${g.index + 1}${who}`;
}

function renderTokens(model, ex) {
  const box = byId('tokens');
  box.replaceChildren();
  for (const g of model.groups) {
    const chips = g.tokens.map((t) => {
      const kind = t.t === 'WORD' ? 'word' : t.t === 'IO_NUMBER' ? 'io' : /^[A-Z]+$/.test(t.t) ? 'ctl' : 'op';
      const text = t.t === 'WORD' ? t.v : t.t === 'IO_NUMBER' ? t.v : t.t === 'NEWLINE' ? '↵' : t.t;
      const name = t.t === 'WORD' ? `word ${t.v}` : t.t === 'IO_NUMBER' ? `IO number ${t.v}` : t.t === 'NEWLINE' ? 'newline' : `operator ${t.t}`;
      return h('li', { class: `chip ${kind}`, title: t.t, 'aria-label': name },
        h('span', { class: 'chip-kind', text: t.t === 'WORD' ? 'W' : t.t === 'IO_NUMBER' ? 'IO' : '' }),
        h('span', { class: 'chip-text', text }));
    });
    g.tokensEl = h('div', { class: 'token-row' },
      h('div', { class: 'row-label', text: groupLabel(g, ex) }),
      h('ul', { class: 'chips', 'aria-label': `Tokens of ${groupLabel(g, ex)}` }, chips));
    box.append(g.tokensEl);
  }
}

function nodeDetail(n) {
  const bits = [];
  if (n.bang) bits.push('!');
  if (n.name != null) bits.push(n.type === 'case' ? `word ${n.name}` : n.name);
  for (const a of n.assigns || []) bits.push(a);
  if (n.words && n.words.length) bits.push(n.words.join(' '));
  for (const r of n.redirs || []) bits.push(`${r.fd}${r.op}${r.word}`);
  return bits.join('  ');
}

let treeSerial = 0;
function treeNode(n, role) {
  const kids = [];
  for (const k of CHILD_KEYS) if (n[k]) kids.push([k, n[k]]);
  (n.commands || []).forEach((c, i) => kids.push([`stage ${i + 1}`, c]));
  (n.items || []).forEach((it) => kids.push([`pattern ${it.patterns.join(' | ')}`, it.body || { type: 'empty' }]));
  const heredocs = (n.redirs || []).filter((r) => r.body != null);
  const head = h('span', { class: 'node-head' },
    role ? h('span', { class: 'node-role', text: role }) : null,
    h('span', { class: `node-type t-${n.type}`, text: n.type }),
    h('code', { class: 'node-detail', text: nodeDetail(n) }));
  const extra = heredocs.map((r) => h('pre', { class: 'heredoc', 'aria-label': `here-document body for ${r.word}`, text: r.body }));
  if (!kids.length) return h('li', { class: 'leaf' }, head, extra);
  const id = `tn${++treeSerial}`;
  const list = h('ul', { id, class: 'node-kids' }, kids.map(([r, c]) => treeNode(c, r)));
  const toggle = h('button', {
    type: 'button', class: 'twisty', 'aria-expanded': 'true', 'aria-controls': id,
    'aria-label': `${role ? role + ': ' : ''}${n.type}`,
    onclick: () => {
      const openNow = toggle.getAttribute('aria-expanded') === 'true';
      toggle.setAttribute('aria-expanded', String(!openNow));
      list.hidden = openNow;
    },
  });
  return h('li', { class: 'branch' }, h('span', { class: 'node-line' }, toggle, head), extra, list);
}

function renderTree(model, ex) {
  const box = byId('tree');
  box.replaceChildren();
  for (const g of model.groups) {
    g.treeEl = h('div', { class: 'tree-block' },
      h('div', { class: 'row-label', text: groupLabel(g, ex) }),
      h('ul', { class: 'tree-root' }, treeNode(g.tree, null)));
    box.append(g.treeEl);
  }
}

function renderExpand(model, ex) {
  const body = h('tbody');
  for (const g of model.groups) {
    if (!g.rows.length) continue;
    g.expandEls = [];
    const head = h('tr', { class: 'group-row' }, h('th', { colspan: '4', scope: 'rowgroup', text: groupLabel(g, ex) }));
    body.append(head);
    g.expandEls.push(head);
    for (const r of g.rows) {
      const tr = h('tr', { class: r.expanded ? '' : 'single' },
        h('th', { scope: 'row' }, h('code', { class: 'raw', text: r.word })),
        h('td', { 'data-label': 'expanded' }, r.expanded && r.expanded.length === 1 ? h('code', { class: 'field plain', text: r.expanded[0] }) : fieldChips(r.expanded)),
        h('td', { 'data-label': 'fields' }, fieldChips(r.split)),
        h('td', { 'data-label': 'final' }, fieldChips(r.final)));
      body.append(tr);
      g.expandEls.push(tr);
    }
  }
  const table = h('table', { class: 'xtable' },
    h('caption', { class: 'sr', text: 'Word expansion steps' }),
    h('thead', {}, h('tr', {},
      h('th', { scope: 'col', text: 'Word' }),
      h('th', { scope: 'col', text: 'Expanded' }),
      h('th', { scope: 'col', text: 'Fields' }),
      h('th', { scope: 'col', text: 'Final' }))),
    body);
  byId('expand').replaceChildren(table);
}

function describe(e, ex) {
  const argv = (a) => a.join(' ');
  switch (e.ev) {
    case 'fork': return `fork: started by ${e.parent}`;
    case 'exec': return `exec ${e.path}: ${argv(e.argv)}`;
    case 'pipe': return `pipe: read fd ${e.read}, write fd ${e.write}`;
    case 'redir': return `redirect fd ${e.fd} ${e.op} ${e.target}`;
    case 'wait': return `wait for ${e.child}: status ${e.status}${e.what ? ` (${e.what})` : ''}`;
    case 'builtin': return `builtin ${argv(e.argv)}`;
    case 'function': return `call function ${e.name}`;
    case 'exit': return `exit status ${e.status}`;
    default: return e.ev;
  }
}

function renderTimeline(model, ex) {
  const n = model.lanes.length;
  const lanesHead = byId('lanes-head');
  lanesHead.style.setProperty('--lanes', n);
  lanesHead.replaceChildren(h('div', { class: 'lane-keys' }, model.lanes.map((pid, i) =>
    h('span', { class: `lane-key c${i % 6}`, title: `pid ${ex.pids[pid]}` },
      h('span', { class: 'swatch' }), `${pid}`))));
  const list = h('ol', { class: 'events', 'aria-label': 'Process events', style: `--lanes:${n}` });
  model.steps.forEach((s, k) => {
    const e = s.e;
    const lane = model.lanes.indexOf(e.pid);
    let from = -1;
    if (e.ev === 'fork') from = model.lanes.indexOf(e.parent);
    if (e.ev === 'wait') from = model.lanes.indexOf(e.child);
    const lo = from < 0 ? lane : Math.min(from, lane);
    const hi = from < 0 ? lane : Math.max(from, lane);
    const cells = model.lanes.map((pid, i) => {
      const sp = model.span[pid];
      const cls = ['cell', `c${i % 6}`];
      if (sp && k >= sp[0] && k <= sp[1]) cls.push('alive');
      if (k === sp[0]) cls.push('first');
      if (k === sp[1]) cls.push('last');
      if (from >= 0 && i >= lo && i <= hi) cls.push('link', e.ev === 'wait' ? 'link-wait' : 'link-fork');
      if (from >= 0 && i === lo) cls.push('link-lo');
      if (from >= 0 && i === hi) cls.push('link-hi');
      if (i === lane) cls.push('dot', `ev-${e.ev}`);
      return h('span', { class: cls.join(' '), 'aria-hidden': 'true' });
    });
    const li = h('li', { class: 'event', 'data-step': k },
      h('span', { class: 'cells' }, cells),
      h('span', { class: 'event-text' },
        h('span', { class: `who c${lane % 6}`, text: e.pid }),
        h('code', { class: 'what', text: describe(e, ex) }),
        h('span', { class: 'when', text: `+${ms(e.t)}` })));
    li.addEventListener('click', () => setStep(k, true));
    s.el = li;
    list.append(li);
  });
  byId('timeline').replaceChildren(list);
}

// ---------- stepping ----------

let data = null;
let model = null;
let example = null;
let step = 0;
let timer = null;

function scrollWithin(box, el) {
  if (!box || !el) return;
  const top = el.offsetTop - box.offsetTop;
  if (top < box.scrollTop || top + el.offsetHeight > box.scrollTop + box.clientHeight) {
    box.scrollTop = Math.max(0, top - box.clientHeight / 3);
  }
}

function setStep(k, follow) {
  if (!model.steps.length) return;
  step = Math.max(0, Math.min(model.steps.length - 1, k));
  const s = model.steps[step];
  model.steps.forEach((x, i) => {
    x.el.classList.toggle('past', i < step);
    x.el.classList.toggle('now', i === step);
    x.el.classList.toggle('future', i > step);
    if (i === step) x.el.setAttribute('aria-current', 'step'); else x.el.removeAttribute('aria-current');
  });
  for (const g of model.groups) {
    const on = g === s.group;
    g.tokensEl.classList.toggle('lit', on);
    g.treeEl.classList.toggle('lit', on);
    for (const r of g.expandEls || []) r.classList.toggle('lit', on);
  }
  const scrub = byId('scrub');
  scrub.value = String(step);
  scrub.setAttribute('aria-valuetext', `Event ${step + 1} of ${model.steps.length}`);
  const where = s.group ? ` — during ${groupLabel(s.group, example).toLowerCase()}` : '';
  byId('step-status').textContent = `Event ${step + 1} of ${model.steps.length}: ${s.e.pid} ${describe(s.e, example)}${where}`;
  byId('prev').disabled = step === 0;
  byId('next').disabled = step === model.steps.length - 1;
  if (follow) {
    scrollWithin(byId('timeline'), s.el);
    if (s.group) {
      scrollWithin(byId('tokens'), s.group.tokensEl);
      scrollWithin(byId('tree'), s.group.treeEl);
      if (s.group.expandEls) scrollWithin(byId('expand'), s.group.expandEls[0]);
    }
  }
}

function stopPlay() {
  if (timer) clearInterval(timer);
  timer = null;
  const b = byId('play');
  b.textContent = 'Play';
  b.setAttribute('aria-label', 'Play');
}

function togglePlay() {
  if (timer) { stopPlay(); return; }
  if (step >= model.steps.length - 1) setStep(0, true);
  const b = byId('play');
  b.textContent = 'Pause';
  b.setAttribute('aria-label', 'Pause');
  timer = setInterval(() => {
    if (step >= model.steps.length - 1) { stopPlay(); return; }
    setStep(step + 1, true);
  }, 650);
}

function showExample(id) {
  stopPlay();
  example = data.examples.find((x) => x.id === id) || data.examples[0];
  for (const b of byId('examples').children) b.setAttribute('aria-pressed', String(b.dataset.id === example.id));
  byId('blurb').textContent = example.blurb;
  const lines = example.source.replace(/\n$/, '').split('\n');
  byId('source').replaceChildren(...lines.map((l, i) =>
    h('span', { class: 'line' }, h('span', { class: 'ln', 'aria-hidden': 'true', text: String(i + 1) }), h('span', { class: 'src', text: l || ' ' }))));
  byId('command').textContent = `$ ${data.command.replace('script.sh', example.file)}`;
  byId('stdout').textContent = example.stdout || '(nothing)';
  byId('stderr').textContent = example.stderr || '(nothing)';
  byId('status').textContent = `exit status ${example.status}`;
  model = buildModel(example);
  renderTokens(model, example);
  renderTree(model, example);
  renderExpand(model, example);
  renderTimeline(model, example);
  const scrub = byId('scrub');
  scrub.max = String(Math.max(0, model.steps.length - 1));
  for (const id of ['tokens', 'tree', 'expand', 'timeline']) byId(id).scrollTop = 0;
  setStep(0, false);
  if (location.hash.slice(1) !== example.id) history.replaceState(null, '', `#${example.id}`);
}

async function main() {
  const res = await fetch('trace-data.json');
  data = await res.json();
  const picker = byId('examples');
  for (const ex of data.examples) {
    picker.append(h('button', { type: 'button', class: 'pick', 'data-id': ex.id, 'aria-pressed': 'false', text: ex.title, onclick: () => showExample(ex.id) }));
  }
  byId('recorded').textContent = `Recorded at build time on ${data.recordedOn} with LC_ALL=C and PATH=/usr/bin:/bin, each script in its own empty temporary folder. Process ids are relabelled; times count from the moment the shell started.`;
  byId('prev').addEventListener('click', () => { stopPlay(); setStep(step - 1, true); });
  byId('next').addEventListener('click', () => { stopPlay(); setStep(step + 1, true); });
  byId('play').addEventListener('click', togglePlay);
  byId('scrub').addEventListener('input', (ev) => { stopPlay(); setStep(Number(ev.target.value), true); });
  showExample(location.hash.slice(1));
}

main().catch((err) => {
  byId('blurb').textContent = `Could not load the recorded traces: ${err.message}`;
});
