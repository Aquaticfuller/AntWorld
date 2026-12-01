'use strict';

const get = selector => document.querySelector(selector);
const timeline = get('#time');
const moves = ['forward', 'right', 'back', 'left'];
const cardinal = ['N', 'E', 'S', 'W'];
const facts = {
  moved: 'Moved', collected: 'Source debit', delivered: 'Depot credit',
  died: 'Died', rejected: 'Rejected', rested: 'Rest completed'
};
const scenarios = {
  conflict: 'The outward route is remembered. The loaded return marks the other branch.',
  'conflict-unmarked': 'The worker returns along the same branch as in the conflict case, with trail deposition disabled.',
  closure: 'The familiar gate closes at the first actual depot credit. The other branch stays open.',
  narrow: 'A fresh worker searches a surface divided by a wall with one opening.',
  'narrow-example': 'Example selected after evaluation. This is the first narrow-opening seed where Local Rule completed three deliveries.',
  original: 'The original trial exposes route memory and local food. Pheromone is disabled.',
  blocked: 'The original blocked control has food behind an impassable barrier.'
};

let views = [], eventTimes = [], now = 0, previous = 0, frame = 0, request = 0;
const seconds = ms => `${(ms / 1000).toFixed(3)} s`;
const point = (trace, x, z) => [(x - trace.origin[0]) / trace.cell_m, (z - trace.origin[1]) / trace.cell_m];
const bearing = heading => (heading - 1) * Math.PI / 2;

function scoreRun(events, setup) {
  const credits = events.filter(e => e.kind === 'delivered' && e.t > setup);
  const first = credits[0];
  const steps = first && events.filter(e => e.kind === 'moved' && e.t > setup && e.id < first.id).length;
  return {deliveries: credits.length, firstMs: first ? first.t - setup : null, steps: steps ?? null};
}

function scorePanel(score) {
  const panel = document.createElement('dl');
  panel.className = 'scores';
  const labels = ['Final deliveries', 'First delivery', 'First trip steps'];
  const values = [`${score.deliveries} / 3`, score.firstMs === null ? '—' : seconds(score.firstMs), score.steps ?? '—'];
  for (const [i, label] of labels.entries()) {
    const metric = document.createElement('div');
    const term = document.createElement('dt');
    const value = document.createElement('dd');
    term.textContent = label;
    value.textContent = values[i];
    metric.append(term, value);
    panel.append(metric);
  }
  return panel;
}

function prepare(trace) {
  if (![1, 2].includes(trace.contract) || !Number.isFinite(trace.end_ms) || trace.end_ms < 1 ||
      !trace.events?.length || trace.events.length > 10000 || trace.width < 1 || trace.width > 100 ||
      trace.height < 1 || trace.height > 100 || trace.cell_m <= 0 || !Array.isArray(trace.decisions)) {
    throw Error('Choose a Worker Pilot v1 or navigation v2 trace.');
  }
  const article = document.createElement('section');
  const title = document.createElement('h2');
  const name = {rule: 'Local Rule', mlp: 'Neural MLP', random: 'Random'}[trace.policy] ?? 'Worker policy';
  title.textContent = name;
  const detail = document.createElement('p');
  detail.textContent = `Seed ${trace.seed} · ${trace.initial_carbs_ug + trace.initial_water_ug} µg at source`;
  const canvas = document.createElement('canvas');
  canvas.width = canvas.height = 630;
  canvas.setAttribute('aria-label', 'Recorded worker positions and physical terrain');
  canvas.setAttribute('role', 'img');
  const ledger = document.createElement('p');
  ledger.className = 'facts';
  const cues = document.createElement('div');
  cues.className = 'cue-panel';
  if (trace.contract === 1) cues.hidden = true;
  const current = document.createElement('p');
  const table = document.createElement('table');
  table.className = 'cue-table';
  table.setAttribute('aria-label', 'Local cues at the recorded decision');
  const headings = table.createTHead().insertRow();
  for (const name of ['Direction', 'Passage', 'Memory', 'Trail', 'Touch']) {
    const cell = document.createElement('th');
    cell.scope = 'col';
    cell.textContent = name;
    headings.append(cell);
  }
  const rows = table.createTBody();
  cues.append(current, table);
  const events = trace.events.filter(e => Object.hasOwn(facts, e.kind));
  const score = scoreRun(events, trace.familiarization_end_ms ?? 0);
  article.append(title, detail, scorePanel(score), canvas, ledger, cues);
  const byId = new Map(trace.events.map(e => [e.id, e]));
  return {trace, name, score, article, canvas, ledger, current, rows, events, byId, drawnDecision: null};
}

function compareRuns(left, right) {
  const a = left.score;
  const b = right.score;
  if (a.deliveries !== b.deliveries) {
    const lead = a.deliveries > b.deliveries ? left : right;
    const other = lead === left ? right : left;
    return `${lead.name} finished more deliveries in this replay (${lead.score.deliveries} vs ${other.score.deliveries}).`;
  }
  if (!a.deliveries) return 'Both finished with zero deliveries in this replay.';
  const completed = `Both finished ${a.deliveries} of 3 deliveries.`;
  if (a.steps !== b.steps) {
    const shorter = a.steps < b.steps ? left : right;
    return `${completed} ${shorter.name} took fewer steps on the first completed trip.`;
  }
  if (a.firstMs !== b.firstMs) {
    const quicker = a.firstMs < b.firstMs ? left : right;
    return `${completed} ${quicker.name} completed the first trip sooner.`;
  }
  return `${completed} First-trip time and steps were equal.`;
}

function showBlindResult(condition) {
  const rule = condition?.rule;
  const model = condition?.['mlp-1'];
  if (!rule || !model) return;
  const trials = arm => Object.values(arm.terminal).reduce((total, count) => total + count, 0);
  get('#blind-counts').textContent = `Held-out trials with 3 completed deliveries · Local Rule ${rule.three}/${trials(rule)} · Neural MLP ${model.three}/${trials(model)}`;
  get('#blind-result').hidden = false;
}

function latestDecision(choices, time) {
  let left = 0, right = choices.length;
  while (left < right) {
    const mid = Math.floor((left + right) / 2);
    if (choices[mid].t <= time) left = mid + 1;
    else right = mid;
  }
  return choices[left - 1];
}

function drawCues(view, decision, act) {
  if (view.trace.contract !== 2 || (!decision && !view.drawnDecision)) return;
  if (view.drawnDecision === decision && view.drawnAct === act) return;
  view.drawnDecision = decision;
  view.drawnAct = act;
  view.current.textContent = decision ? `${seconds(decision.t)} · ${decision.familiarizing ? 'Setup' : 'Policy'} · ${act}` : '';
  view.rows.replaceChildren();
  if (!decision || decision.heading >= 4) return;
  const probed = decision.input[26] === 1;
  for (const [side, direction] of moves.entries()) {
    const heading = document.createElement('th');
    heading.scope = 'row';
    heading.textContent = `${direction} · ${cardinal[(decision.heading + side) % 4]}`;
    const row = view.rows.insertRow();
    row.append(heading);
    if (direction === decision.intent) row.dataset.chosen = '';
    const edge = 6 + 5 * side;
    const noSample = side !== 0 && !probed;
    const strength = decision.input[27 + 2 * side];
    for (const value of [decision.input[edge] ? 'Open' : 'Unavailable',
                         decision.input[edge + 3] ? 'Known' : '—',
                         noSample ? '—' : strength ? strength.toFixed(3) : '0',
                         !probed ? '—' : decision.input[28 + 2 * side] ? 'Barrier' : 'Clear']) {
      row.insertCell().textContent = value;
    }
  }
}

function draw(view) {
  const {trace, canvas, ledger, events, byId} = view;
  const context = canvas.getContext('2d');
  const unit = canvas.width / Math.max(trace.width, trace.height);
  const x = cell => (cell + .5) * unit;
  const y = cell => (trace.height - cell - .5) * unit;
  const rectangle = (cell, color, padding = 1) => {
    context.fillStyle = color;
    context.fillRect(x(cell[0]) - unit / 2 + padding, y(cell[1]) - unit / 2 + padding, unit - 2 * padding, unit - 2 * padding);
  };
  const circle = (cell, radius, color) => {
    context.fillStyle = color;
    context.beginPath();
    context.arc(x(cell[0]), y(cell[1]), radius * unit, 0, Math.PI * 2);
    context.fill();
  };
  context.fillStyle = '#14211c';
  context.fillRect(0, 0, canvas.width, canvas.height);
  for (let row = 0; row < trace.height; row++) {
    for (let col = 0; col < trace.width; col++) rectangle([col, row], '#3c5347');
  }
  for (const wall of trace.blocked) rectangle(wall, '#52616a', 2);
  rectangle(trace.depot, '#f7c877', unit * .17);
  const gate = byId.get(trace.gate_delivery);
  if (gate && now >= gate.t) rectangle(trace.closed_passage, '#ae644f', 2);

  let cell = trace.depot, recent, cargo = 0, delivered = 0, trips = 0, heading, spent = 0;
  const deposits = new Map();
  context.beginPath();
  context.moveTo(x(cell[0]), y(cell[1]));
  for (const event of events) {
    if (event.t > now) break;
    const mass = event.carbs_ug + event.water_ug;
    if (event.kind === 'moved') {
      const target = point(trace, event.x, event.z);
      heading = Math.atan2(y(target[1]) - y(cell[1]), x(target[0]) - x(cell[0]));
      cell = target;
      context.lineTo(x(cell[0]), y(cell[1]));
      if (event.deposited_units) deposits.set(cell.join(','), cell);
    }
    if (event.kind === 'collected') {
      cargo += mass;
      spent += mass;
    }
    if (event.kind === 'delivered') {
      cargo -= mass;
      if (event.t > (trace.familiarization_end_ms ?? 0)) {
        delivered += mass;
        trips++;
      }
    }
    recent = event;
  }
  context.strokeStyle = '#98b6a4';
  context.lineWidth = 2.5;
  context.stroke();
  for (const mark of deposits.values()) circle([mark[0] + .25, mark[1] + .25], .052, '#dcb5f5');
  const available = trace.initial_carbs_ug + trace.initial_water_ug - spent;
  if (available > 0) circle(trace.source, .12 + .15 * Math.sqrt(available / (available + spent)), '#b7d8a3');

  const decision = latestDecision(trace.decisions, now);
  const result = byId.get(decision?.result);
  const active = result && now < result.t;
  let act = decision?.intent;
  if (trace.contract === 2 && active) {
    const elapsed = now - decision.t;
    if (result.kind === 'rested' && act === 'wait') {
      act = 'Stationary probe';
      circle(cell, .35, '#80629c');
    }
    if (result.kind === 'moved') {
      const slot = moves.indexOf(act);
      if (slot >= 0 && decision.heading < 4) {
        const turn = [0, 1, 2, -1][slot] * Math.PI / 2;
        const turning = elapsed < decision.turn_ms;
        heading = bearing(decision.heading) + turn * (turning ? elapsed / decision.turn_ms : 1);
        act = turning ? `Turning ${act}` : `Moving ${act}`;
        if (get('#smooth').checked && !turning) {
          const a = point(trace, ...decision.position);
          const b = point(trace, result.x, result.z);
          const progress = (elapsed - decision.turn_ms) / (result.t - decision.t - decision.turn_ms);
          cell = a.map((axis, i) => axis + (b[i] - axis) * progress);
        }
      }
    }
  } else if (decision && Number.isInteger(decision.heading) && decision.heading < 4 && heading === undefined) {
    heading = bearing(decision.heading);
  }
  circle(cell, .21, recent?.kind === 'died' ? '#d69281' : '#141914');
  if (heading !== undefined) {
    context.save();
    context.translate(x(cell[0]), y(cell[1]));
    context.rotate(heading);
    context.fillStyle = cargo ? '#aff0b5' : '#eff0dd';
    context.beginPath();
    context.moveTo(.24 * unit, 0);
    context.lineTo(.04 * unit, -.09 * unit);
    context.lineTo(.04 * unit, .09 * unit);
    context.fill();
    context.restore();
  }

  const last = recent ? `${facts[recent.kind]} #${recent.id} at ${seconds(recent.t)}.` : 'At the depot.';
  const ended = now >= trace.end_ms ? ` End · ${trace.terminal}.` : '';
  const credited = trace.contract === 2 ? 'credited by policy' : 'credited';
  ledger.textContent = `${trips} trips · ${delivered} µg ${credited} · ${cargo} µg carried. ${last}${ended}`;
  drawCues(view, decision, act);
}

function render() {
  timeline.value = Math.round(now);
  get('#clock').value = seconds(now);
  for (const view of views) draw(view);
}

function stop() {
  cancelAnimationFrame(frame);
  frame = 0;
  get('#play').textContent = 'Play';
}

function load(traces) {
  stop();
  views = traces.map(prepare);
  get('#boards').replaceChildren(...views.map(view => view.article));
  eventTimes = [...new Set(views.flatMap(({trace, events}) => [
    ...events.map(e => e.t), ...trace.decisions.flatMap(d => d.turn_ms ? [d.t, d.t + d.turn_ms] : [d.t])
  ]))].sort((a, b) => a - b);
  timeline.max = Math.max(...traces.map(trace => trace.end_ms));
  timeline.disabled = get('#play').disabled = get('#next').disabled = get('#end').disabled = false;
  get('#smooth-label').hidden = traces.every(t => t.contract === 1);
  get('#skip').hidden = traces.every(t => !t.familiarization_end_ms);
  const keys = ['contract', 'world', 'family', 'width', 'height', 'cell_m', 'origin', 'depot', 'source', 'blocked',
                'initial_carbs_ug', 'initial_water_ug', 'initial_energy_nj', 'closed_passage', 'trails', 'familiarization_end_ms'];
  const matched = traces.every(t => keys.every(key => JSON.stringify(t[key]) === JSON.stringify(traces[0][key])));
  get('#status').textContent = matched ? '' : 'World inputs differ. Use the two views for visual comparison only.';
  const comparable = matched && views.length === 2;
  get('#comparison').hidden = !comparable;
  get('#blind-result').hidden = true;
  if (comparable) {
    get('#trial-result').textContent = compareRuns(...views);
    get('#score-origin').textContent = get('#skip').hidden ? 'Final scores from committed depot credits.' :
      'Final scores start after the shared setup trip.';
  }
  now = 0;
  render();
}

async function readJson(path) {
  const reply = await fetch(path);
  if (!reply.ok) throw Error(`Unavailable · ${path}`);
  return reply.json();
}

async function recorded() {
  const current = ++request;
  const scenario = get('#scenario').value;
  const arms = ['rule', 'mlp-1'];
  const paths = scenario === 'original' ? ['evidence/trace-blind-0-rule.json', 'evidence/trace-blind-0-mlp-1.json'] :
    scenario === 'blocked' ? ['evidence/trace-control-0-mlp-1.json'] :
    scenario === 'narrow-example' ? arms.map(arm => `navigation/examples/trace-narrow-56203-${arm}.json`) :
    arms.map(arm => `navigation/evidence/trace-${scenario}-${arm}.json`);
  try {
    const traces = await Promise.all(paths.map(readJson));
    if (current !== request) return;
    load(traces);
    get('#scenario-note').textContent = scenarios[scenario];
    if (traces[0].contract === 2 && !get('#comparison').hidden) {
      const analysis = await readJson('navigation/evidence/analysis.json').catch(() => null);
      if (current === request) showBlindResult(analysis?.conditions?.[traces[0].family]);
    }
  } catch (_) {
    if (current === request) get('#status').textContent = 'Open via the local server, or choose the trace JSON files.';
  }
}

get('#load').onclick = get('#scenario').onchange = recorded;
get('#files').onchange = async event => {
  const files = Array.from(event.target.files);
  if (!files.length) return;
  const current = ++request;
  try {
    if (files.length > 2 || files.some(file => file.size > 2_000_000)) throw Error('Choose one or two trace files.');
    const traces = await Promise.all(files.map(async file => JSON.parse(await file.text())));
    if (current === request) {
      load(traces);
      get('#scenario-note').textContent = 'Local traces';
    }
  } catch (error) {
    if (current === request) get('#status').textContent = error.message;
  }
};
function tick(real) {
  now = Math.min(Number(timeline.max), now + (real - previous) * Number(get('#speed').value));
  previous = real;
  render();
  if (now < Number(timeline.max)) frame = requestAnimationFrame(tick);
  else stop();
}
get('#play').onclick = () => {
  if (frame) { stop(); return; }
  if (now >= Number(timeline.max)) now = 0;
  get('#play').textContent = 'Pause';
  previous = performance.now();
  frame = requestAnimationFrame(tick);
};
get('#next').onclick = () => {
  stop();
  now = eventTimes.find(t => t > now) ?? Number(timeline.max);
  render();
};
get('#skip').onclick = () => {
  stop();
  now = Math.max(...views.map(({trace}) => trace.familiarization_end_ms ?? 0));
  render();
};
get('#end').onclick = () => {
  stop();
  now = Number(timeline.max);
  render();
};
timeline.oninput = () => { stop(); now = Number(timeline.value); render(); };
get('#smooth').onchange = render;
const selected = new URLSearchParams(location.search).get('case');
if (Object.hasOwn(scenarios, selected)) get('#scenario').value = selected;
if (location.protocol !== 'file:') recorded();
