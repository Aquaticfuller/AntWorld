'use strict';

const element = id => document.getElementById(id);
const timeline = element('time');
const scenario = element('scene');
const options = new URLSearchParams(location.search);
const recording = options.get('study') === 'search' ? 'search' : 'varied';
element('trial-data').href = `${recording}/paired.csv`;
element('outcome-data').href = `${recording}/analysis.json`;
const fmt = ms => `${(ms/1000).toFixed(3)} s`;
const arms = {new: 'New reward', old: 'Old reward', rule: 'Local Rule'};
const phases = {initial: 'Initial', middle: 'Intermediate', final: 'Selected final'};
const taskNames = {rest: 'Rest', explore: 'Explore', 'seek-water': 'Seek water', 'seek-food': 'Seek food',
  ingest: 'Ingest into crop', 'offer-queen': 'Feed queen', 'feed-brood': 'Feed larva', 'offer-peer': 'Feed nestmate'};
const sources = {none: 'Outside direct sensing', direct: 'Direct local cue', remembered: 'Remembered legal route', withheld: 'Remembered route withheld'};
let index, freeze, results, views = [], cuts = [], now = 0, frameId = 0, previousClock = 0, revision = 0;

async function json(path) {
  const response = await fetch(`${recording}/${path}`);
  if (!response.ok) throw Error(`Could not load ${path}`);
  return response.json();
}

function createView(trace, spec) {
  if (trace.contract !== 'local-worker-hydration-v1' || trace.seed !== spec.seed || trace.condition !== spec.condition ||
      trace.arm !== spec.native_arm || trace.route !== spec.route) throw Error('Replay identity differs');
  const box = document.createElement('section');
  box.className = 'trial';
  box.innerHTML = `<h2></h2><p class="summary"></p><canvas class="map" width="400" height="400" role="img"
    aria-label="Water, food, walls, stationary recipients, and the worker's committed path"></canvas>
    <canvas class="profile" role="img" aria-label="Body water across recorded cuts and current replay time"></canvas>
    <dl class="metric"><div><dt>Body water</dt><dd data-water></dd></div><div><dt>Post-return queen sugar</dt><dd data-queen></dd></div>
    <div><dt>Post-return larva protein</dt><dd data-brood></dd></div></dl><p class="action"></p><p class="event"></p><p class="cue"></p>`;
  const find = selector => box.querySelector(selector);
  const update = freeze.selected_updates[spec.arm]?.[spec.stage];
  const stage = update !== undefined ? ` · ${phases[spec.stage]} (${update})` : '';
  find('h2').textContent = `${arms[spec.arm]}${stage}`;
  const r = trace.renewal, s = trace.score;
  const status = r.full_chain ? 'Full chain completed' : s.death ? `Died at ${fmt(s.death_ms)}` :
    s.survived ? 'Survived, full chain incomplete' : 'Stopped at decision limit';
  find('.summary').textContent = `Seed ${trace.seed} · ${status}`;
  const byId = new Map(trace.ants.map(ant => [ant.id, ant]));
  const worker = trace.ants.find(ant => ant.role === 'worker');
  const facts = trace.events.filter(e => e.actor === worker.id && (['collected','ingested','transferred','rejected','died'].includes(e.kind) ||
    (e.kind === 'physiology' && e.mass_ug.some(Boolean))));
  return {box, find, trace, worker, byId, facts};
}

function drawMap(view, completed, alive) {
  const canvas = view.find('.map'), {trace, worker} = view;
  const ctx = canvas.getContext('2d'), size = canvas.width/trace.width;
  const point = ([x,z]) => [(x+.5)*size, (trace.height-z-.5)*size];
  function square([x,z], color, pad = 1) {
    ctx.fillStyle = color;
    ctx.fillRect(x*size+pad, (trace.height-z-1)*size+pad, size-2*pad, size-2*pad);
  }
  function dot(cell, color, radius) {
    const [x,y] = point(cell);
    ctx.fillStyle = color;
    ctx.beginPath(); ctx.arc(x,y,size*radius,0,Math.PI*2); ctx.fill();
  }
  const cell = pos => pos.map(axis => Math.round(axis/trace.cell_m));
  ctx.fillStyle = '#192820'; ctx.fillRect(0,0,canvas.width,canvas.height);
  for (let z=0; z<trace.height; z++) for (let x=0; x<trace.width; x++) square([x,z], '#324c3d');
  for (const wall of trace.walls) square(wall, '#787263');
  square(trace.water, '#78b4de', 9);
  square(trace.food, '#ecad64', 9);
  const colors = {queen: '#eec687', larva: '#f0efd3', nestmate: '#d997af'};
  for (const ant of trace.ants) if (ant !== worker) dot(ant.cell, colors[ant.role], ant.role === 'queen' ? .32 : .21);
  ctx.beginPath(); ctx.moveTo(...point(worker.cell));
  for (const step of completed) if (step.feedback === 'moved') ctx.lineTo(...point(cell(step.after)));
  ctx.strokeStyle = '#9bdeb1'; ctx.lineWidth = 2; ctx.globalAlpha = .45; ctx.stroke(); ctx.globalAlpha = 1;
  dot(completed.length ? cell(completed.at(-1).after) : worker.cell, alive ? '#8aefb4' : '#ef9786', .25);
}

function drawHydration(view, elapsed) {
  const {trace} = view;
  const canvas = view.find('.profile');
  const w = canvas.clientWidth, h = canvas.clientHeight;
  if (canvas.width !== w || canvas.height !== h) { canvas.width = w; canvas.height = h; }
  const ctx = canvas.getContext('2d'), x = ms => 5+(w-10)*ms/trace.horizon_ms, y = ug => h-5-(h-10)*ug/120;
  ctx.clearRect(0,0,w,h);
  ctx.strokeStyle = '#55695a'; ctx.beginPath(); ctx.moveTo(x(0),y(72)); ctx.lineTo(x(trace.horizon_ms),y(72)); ctx.stroke();
  ctx.beginPath(); ctx.moveTo(x(0),y(trace.steps[0].input[1]*120));
  for (const step of trace.steps) ctx.lineTo(x(step.end_ms),y(step.hydration_ug));
  ctx.strokeStyle = '#7fbeda'; ctx.lineWidth = 2; ctx.stroke();
  ctx.beginPath(); ctx.moveTo(x(elapsed),0); ctx.lineTo(x(elapsed),h); ctx.strokeStyle = '#eac38a'; ctx.lineWidth = 1; ctx.stroke();
}

function describe(fact, view) {
  const types = ['sugar','protein','water','other'];
  const dose = fact.mass_ug.flatMap((m,i) => m ? [`${m} µg ${types[i]}`] : []).join(', ');
  const who = view.byId.get(fact.recipient)?.role;
  const verbs = {collected: `Collected ${dose}`, ingested: `Ingested ${dose}`, physiology: `Absorbed ${dose}`,
    transferred: `Transferred ${dose} to ${who}`, rejected: `Core rejected the action (${fact.outcome})`,
    died: fact.payload === 2 ? 'Died of dehydration' : 'Died after depleting energy'};
  return `${verbs[fact.kind]} · Fact ${fact.id} at ${fmt(fact.time_ms)}`;
}

function draw(view) {
  const {trace, find, facts, byId} = view;
  const elapsed = Math.min(now, trace.score.end_ms);
  const completed = trace.steps.filter(step => step.end_ms <= elapsed);
  const last = completed.at(-1);
  const decision = trace.steps[Math.min(completed.length, trace.steps.length-1)];
  drawMap(view, completed, !trace.score.death || now < trace.score.death_ms);
  drawHydration(view, elapsed);
  const post = trace.renewal.recovery_ms;
  let sugar = 0, protein = 0;
  for (const e of facts) {
    if (e.time_ms > elapsed) break;
    if (e.kind !== 'transferred' || post < 0 || e.time_ms <= post) continue;
    const role = byId.get(e.recipient)?.role;
    if (role === 'queen') sugar += e.mass_ug[0];
    if (role === 'larva') protein += e.mass_ug[1];
  }
  find('[data-water]').textContent = `${last?.hydration_ug ?? Math.round(decision.input[1]*120)} µg`;
  find('[data-queen]').textContent = `${sugar} µg`;
  find('[data-brood]').textContent = `${protein} µg`;
  find('.action').textContent = now >= trace.score.end_ms ? `Trial ended at ${fmt(trace.score.end_ms)}` :
    `${taskNames[decision.task]} · ${fmt(decision.at_ms)} to ${fmt(decision.end_ms)}`;
  const seen = facts.findLast(e => e.time_ms <= elapsed);
  find('.event').textContent = seen ? describe(seen, view) : 'Waiting for the first committed material event';
  const marker = trace.renewal.renewed_demand_ms;
  const demand = marker >= 0 && marker <= elapsed ? ` · Renewed demand at ${fmt(marker)}` : '';
  find('.cue').textContent = `${sources[decision.water_cue]}${demand}`;
}

function render() {
  timeline.value = Math.round(now);
  element('clock').value = fmt(now);
  for (const view of views) draw(view);
}

function pause() {
  cancelAnimationFrame(frameId);
  frameId = 0;
  element('play').textContent = 'Play 4×';
}

function frame(clock) {
  now = Math.min(+timeline.max, now+4*(clock-previousClock));
  previousClock = clock;
  render();
  if (now >= +timeline.max) pause();
  else frameId = requestAnimationFrame(frame);
}

function seek(ms) { pause(); now = ms; render(); }

async function load() {
  pause();
  const request = ++revision;
  const scene = index.scenes[scenario.value];
  const keys = scene.panels;
  for (const id of ['play','previous','next','end','demand','time']) element(id).disabled = true;
  try {
    const traces = await Promise.all(keys.map(key => json(`${key}.json`)));
    if (request !== revision) return;
    if (traces.some(trace => trace.seed !== traces[0].seed)) throw Error('World seeds differ');
    views = traces.map((trace,i) => createView(trace, index.witnesses[keys[i]]));
    element('boards').replaceChildren(...views.map(view => view.box));
    cuts = [...new Set(views.flatMap(({trace,facts}) => [0, ...trace.steps.map(s => s.end_ms), ...facts.map(e => e.time_ms)]))].sort((a,b) => a-b);
    timeline.max = traces[0].horizon_ms;
    const stats = results.conditions.mixed;
    element('result').textContent = `Full chains in the mixed blind set · ${['rule','old','new'].map(arm =>
      `${arms[arm]} ${stats[arm].full_chain.successes}/${stats[arm].full_chain.cases}`).join(' · ')}`;
    element('status').textContent = '';
    for (const id of ['play','previous','next','end','time']) element(id).disabled = false;
    element('demand').disabled = traces.every(t => t.renewal.renewed_demand_ms < 0);
    seek(0);
  } catch (error) {
    if (request === revision) element('status').textContent = error.message;
  }
}

scenario.onchange = load;
element('play').onclick = () => {
  if (frameId) { pause(); return; }
  if (now >= +timeline.max) now = 0;
  previousClock = performance.now();
  element('play').textContent = 'Pause';
  frameId = requestAnimationFrame(frame);
};
element('previous').onclick = () => seek(cuts.findLast(t => t < now) ?? 0);
element('next').onclick = () => seek(cuts.find(t => t > now) ?? +timeline.max);
element('end').onclick = () => seek(+timeline.max);
element('demand').onclick = () => seek(Math.min(...views.map(v => v.trace.renewal.renewed_demand_ms).filter(ms => ms >= 0)));
timeline.oninput = () => seek(+timeline.value);
window.addEventListener('resize', render);

Promise.all([json('replays.json'), json('assessment.json'), json('analysis.json')]).then(([replays, assessment, analysis]) => {
  index = replays; freeze = assessment; results = analysis;
  const knownScenes = ['learning','comparison','route','blocked','failure','old-learning'];
  for (const key of knownScenes) if (index.scenes[key]) scenario.add(new Option(index.scenes[key].label,key));
  const requested = options.get('view');
  if (requested && index.scenes[requested]) scenario.value = requested;
  scenario.disabled = false;
  return load();
}).catch(error => { element('status').textContent = error.message; });
