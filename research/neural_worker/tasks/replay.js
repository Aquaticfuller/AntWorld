'use strict';

const select = selector => document.querySelector(selector);
const timeline = select('#time');
const tasks = {
  rest: 'Rest', explore: 'Explore', 'seek-water': 'Seek water', 'seek-food': 'Seek food', ingest: 'Ingest from cargo',
  'offer-queen': 'Offer food to queen', 'feed-brood': 'Feed larva', 'offer-peer': 'Offer food to nestmate'
};
const labels = ['Water source', 'Food source', 'Queen', 'Larva', 'Adult nestmate'];
const scores = {
  water_absorbed_ug: 'Own water absorbed', carbs_ingested_ug: 'Own carbohydrate',
  queen_carbs_ug: 'Queen carbohydrate', brood_protein_ug: 'Larva protein'
};
const names = {rule: 'Local Rule', rnn: 'Recurrent policy'};
const fmt = ms => `${(ms / 1000).toFixed(3)} s`;
let views = [], times = [], now = 0, raf = 0, lastClock = 0, revision = 0;

function readJson(path) {
  return fetch(path).then(response => {
    if (!response.ok) throw Error(`Missing recording ${path}`);
    return response.json();
  });
}

function createView(trace) {
  const box = document.createElement('section');
  box.dataset.arm = trace.arm;
  const title = document.createElement('h2');
  title.textContent = names[trace.arm];
  const summary = document.createElement('p');
  const deaths = ['', 'energy depletion', 'dehydration', 'fixture'];
  const status = trace.score.survived ? 'Survived the trial' : trace.score.death ?
    `Died of ${deaths[trace.score.death]} at ${fmt(trace.score.death_ms)}` : 'Decision budget reached';
  summary.textContent = `Seed ${trace.seed} · ${status}`;
  const metricBox = document.createElement('dl');
  metricBox.className = 'score';
  for (const [key, label] of Object.entries(scores)) {
    const block = document.createElement('div');
    const term = document.createElement('dt');
    const number = document.createElement('dd');
    term.textContent = label;
    number.textContent = `${trace.score[key]} µg`;
    number.dataset.metric = key;
    block.append(term, number);
    metricBox.append(block);
  }
  const canvas = document.createElement('canvas');
  canvas.className = 'map';
  canvas.width = canvas.height = 450;
  canvas.setAttribute('role', 'img');
  canvas.setAttribute('aria-label', 'Terrain, supplies, stationary nestmates and committed worker positions');
  const action = document.createElement('p');
  action.className = 'action';
  const fact = document.createElement('p');
  fact.className = 'causal-fact';
  const body = document.createElement('p');
  const sensed = document.createElement('table');
  sensed.setAttribute('aria-label', 'Cues in the local observation');
  const head = sensed.createTHead().insertRow();
  for (const label of ['Local cue', 'Distance or contact', 'Demand signal']) {
    const th = document.createElement('th');
    th.scope = 'col';
    th.textContent = label;
    head.append(th);
  }
  const cues = sensed.createTBody();
  const rows = labels.map(label => {
    const row = cues.insertRow();
    const th = document.createElement('th');
    th.scope = 'row';
    th.textContent = label;
    row.append(th);
    return [row.insertCell(), row.insertCell()];
  });
  box.append(title, summary, metricBox, canvas, action, fact, body, sensed);
  const focal = trace.ants.find(ant => ant.role === 'worker').id;
  const updates = trace.events.filter(event => event.actor === focal &&
    ((event.kind === 'physiology' && event.mass_ug.some(Boolean)) || event.kind === 'died'));
  return {box, trace, canvas, action, fact, body, rows, updates};
}

function committedMessage(event, trace) {
  const types = ['carbohydrate', 'protein', 'water', 'other'];
  const dose = event.mass_ug.map((value, i) => value ? `${value} µg ${types[i]}` : '').filter(Boolean).join(', ');
  const peer = trace.ants.find(a => a.id === event.recipient)?.role;
  const notes = {
    moved: 'Moved one legal step', collected: `Collected ${dose}`, ingested: `Moved into own crop · ${dose}`,
    transferred: `Transferred to ${peer} · ${dose}`, physiology: dose ? `Physiology event · absorbed ${dose}` : 'A local need changed',
    rested: 'Rest completed', rejected: `Proposal rejected · Core outcome ${event.outcome}`,
    died: 'Native death event', native: 'A local physiology event changed the observation'
  };
  return `${notes[event.kind] ?? event.kind} · fact ${event.id} at ${fmt(event.time_ms)}`;
}

function drawMap(view, location, alive) {
  const {canvas, trace} = view;
  const c = canvas.getContext('2d');
  const scale = canvas.width / trace.width;
  const square = ([x,z], color, padding = 1) => {
    c.fillStyle = color;
    c.fillRect(x*scale+padding, (trace.height-1-z)*scale+padding, scale-2*padding, scale-2*padding);
  };
  const dot = ([x,z], color, radius) => {
    c.fillStyle = color;
    c.beginPath();
    c.arc((x+.5)*scale, (trace.height-.5-z)*scale, radius*scale, 0, Math.PI*2);
    c.fill();
  };
  c.fillStyle = '#14241c';
  c.fillRect(0, 0, canvas.width, canvas.height);
  for (let z=0; z<trace.height; z++) for (let x=0; x<trace.width; x++) square([x,z], '#2e4639');
  for (const wall of trace.walls) square(wall, '#777365', 2);
  square(trace.water, '#7bbbdf', 8);
  square(trace.food, '#ef9d66', 8);
  const color = {queen:'#eed08d', larva:'#eee2b9', nestmate:'#d997ae'};
  for (const ant of trace.ants) if (ant.role !== 'worker') dot(ant.cell, color[ant.role], ant.role === 'queen' ? .34 : .22);
  dot(location.map(m => Math.round(m/trace.cell_m)), alive ? '#82efbf' : '#ee9c90', .25);
}

function draw(view) {
  const {trace, action, fact, body, rows, updates} = view;
  const elapsed = Math.min(now, trace.score.end_ms);
  let selected = trace.steps[0];
  let completed;
  let event;
  for (const step of trace.steps) {
    if (step.at_ms > elapsed) break;
    selected = step;
    if (step.end_ms <= elapsed) {
      completed = step;
      if (step.fact) event = trace.events[step.fact-1];
    }
  }
  const local = selected.input;
  drawMap(view, completed?.after ?? selected.before, !trace.score.death || now < trace.score.death_ms);
  const cut = elapsed >= selected.end_ms && selected.feedback === 'none' ? ' · Cut off' : '';
  action.textContent = `${tasks[selected.task]} · ${fmt(selected.at_ms)} to ${fmt(selected.end_ms)}${cut}`;
  const latest = updates.findLast(update => update.time_ms <= elapsed);
  if (latest && (!event || latest.id > event.id)) event = latest;
  fact.textContent = event ? committedMessage(event, trace) : 'Awaiting the first committed result';
  body.textContent = `At choice · body water ${Math.round(100*local[1])}% · energy ${Math.round(100*local[0])}% · crop fill ${Math.round(100*(1-local[2]))}%`;
  for (const [i,[contact, demand]] of rows.entries()) {
    const at = 18+i*3;
    contact.textContent = local[at] ? local[at+1] ? 'In contact' : 'Sensed' : 'Not sensed';
    demand.textContent = i >= 2 && local[at] ? `${Math.round(100*local[at+2])}%` : '—';
  }
}

function render() {
  timeline.value = Math.round(now);
  select('#clock').value = fmt(now);
  for (const view of views) draw(view);
}

function pause() {
  cancelAnimationFrame(raf);
  raf = 0;
  select('#compare').textContent = 'Play 4×';
}

function frame(clock) {
  now = Math.min(+timeline.max, now + 4*(clock-lastClock));
  lastClock = clock;
  render();
  if (now === +timeline.max) pause();
  else raf = requestAnimationFrame(frame);
}

async function load() {
  pause();
  const ticket = ++revision;
  const condition = select('#condition').value;
  try {
    const [analysis, ...traces] = await Promise.all([
      readJson('evidence/analysis.json'), ...['rule','rnn'].map(arm => readJson(`evidence/trace-${condition}-${arm}.json`))
    ]);
    if (ticket !== revision) return;
    if (traces.some(trace => trace.contract !== 'local-worker-task-v1' || trace.condition !== condition) || traces[0].seed !== traces[1].seed) {
      throw Error('Paired recording identity differs');
    }
    views = traces.map(createView);
    select('#boards').replaceChildren(...views.map(view => view.box));
    times = [...new Set(views.flatMap(({trace, updates}) => [
      ...trace.steps.flatMap(step => [step.at_ms,step.end_ms]), ...updates.map(event => event.time_ms)
    ]))].sort((a,b) => a-b);
    timeline.max = Math.max(...traces.map(trace => trace.score.end_ms));
    for (const id of ['#compare','#back','#next','#end','#time']) select(id).disabled = false;
    now = 0;
    const conditionStats = analysis.conditions[condition];
    const rule = conditionStats.rule, candidate = conditionStats.rnn;
    select('#result').textContent = condition === 'mixed' ? 'Blind trials with all four material goals and survival' :
      'Blind trials with survival to 24 simulated seconds';
    const metric = condition === 'mixed' ? 'joint' : 'survived';
    select('#totals').textContent = `Local Rule ${rule[metric]}/${rule.cases} · Recurrent policy ${candidate[metric]}/${candidate.cases} · Memory reset ${conditionStats.reset[metric]}/${conditionStats.reset.cases}`;
    select('#comparison').hidden = false;
    select('#status').textContent = '';
    render();
  } catch (error) {
    if (ticket === revision) select('#status').textContent = error.message;
  }
}

function seek(time) {
  pause();
  now = time;
  render();
}

select('#condition').onchange = load;
select('#compare').onclick = () => {
  if (raf) { pause(); return; }
  if (now === +timeline.max) now = 0;
  lastClock = performance.now();
  select('#compare').textContent = 'Pause';
  raf = requestAnimationFrame(frame);
};
select('#next').onclick = () => seek(times.find(t => t > now) ?? +timeline.max);
select('#back').onclick = () => seek(times.findLast(t => t < now) ?? 0);
select('#end').onclick = () => seek(+timeline.max);
timeline.oninput = () => seek(+timeline.value);
const condition = new URLSearchParams(location.search).get('condition');
if (condition && Array.from(select('#condition').options).some(option => option.value === condition)) select('#condition').value = condition;
load();
