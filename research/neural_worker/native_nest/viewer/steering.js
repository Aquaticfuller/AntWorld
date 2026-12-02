import { lowerIndex } from "./recorded-motion.mjs";

const node = id => document.getElementById(id);
const english = {
  title: "How a worker changes direction",
  otherLanguage: "ZH",
  summary: "Food is placed while the same worker is already moving. Compare what it sees, where it turns and what it actually collects.",
  loading: "Loading recordings…", unavailable: "The native recordings are unavailable. Start the local AntWorld replay server.",
  study: "Study", nest: "Founding seed", condition: "Change during the walk", view: "Map",
  first: "First training run", ranked: "Paired-outcome training", mirror: "Left-right test", shared: "Shared short-step scorer",
  east: "East nest", north: "North nest", cue: "Food appears nearby", sham: "Same food outside sensing range",
  "paired-cue": "One nearby cue", "paired-mirror": "Opposite nearby cue",
  competition: "Two competing cues", "paired-steady": "No new nearby cue",
  close: "First 12 seconds", full: "Full trajectory", play: "Play", pause: "Pause", restart: "Watch the first 12 s",
  cueJump: "Jump to the new source", speed: "Speed", left: "Left panel", right: "Right panel",
  native: "Native policy", rule: "Fixed rule", initial: "Initial network", mlp: "Trained network", unmirrored: "Same weights without reflection",
  nearBefore: "Shared leg in progress. The new food has not been placed yet.",
  waiting: "Food placed. The worker is completing the shared leg.", after: "Shared leg completed. The following steps can diverge.",
  worker: "Worker", surface: "Surface", beforeSense: "Next local review pending", seen: "New source sensed",
  notSeen: "New source outside the latest sampled cues", forward: "forward", turnRight: "right", back: "back", turnLeft: "left",
  chose: "Selected", moved: "move committed", pending: "awaiting the recorded outcome", noReview: "No steering review captured yet",
  collect: "First collection", taken: "From new sources", depot: "Delivered to the nest", depth: "Recorded height",
  deliver: "Depot credit", compare: "Compare other controllers", response: "First cue review", firstReview: "First decision",
  firstMove: "Decision step completed", intake: "Worker crop intake", firstIntake: "First crop intake",
  localScores: "Local direction scores", foodSignal: "Food", trailSignal: "Trail", unavailableStep: "Unavailable",
  noScores: "No decision yet", "no-food": "Native choice · no directional food cue", tie: "Tied scores · native choice",
  rejected: "Action rejected by Core",
  sharedScore: "Shared MLP", sharedNote: "Directions follow the ant’s heading. Compare the food and trail inputs, chosen direction, and actual pickup, crop intake and depot credit.",
  end: "Window ended", none: "No recorded collection", died: "Worker died", outside: "Worker outside this close-up",
  metadata: "Physics 157 · synchronized top views · directions are relative to the worker’s heading",
  legend: "Gold diamonds mark introduced food locations. Dots mark existing sources. Solid lines show committed paths. Motion between endpoints uses the recorded turn and translation times.",
  report: "Results and experiment boundaries",
};
const studies = [["first", "steering-first.json"], ["ranked", "steering-ranked.json"], ["mirror", "steering.json"],
  ["shared", "steering-shared.json.gz"]];
const directions = ["forward", "turnRight", "back", "turnLeft"];
const arrows = ["↑", "→", "↓", "←"];
const records = new Map();
let chinese, labels = english, pair, stamp, clipEnd, playing = false, handle, previousTick;
let cards = [];

const t = key => labels[key];
const seconds = ms => `${(ms / 1000).toFixed(3)} s`;
const amount = fact => fact.mass_ug.reduce((sum, component) => sum + component, 0);
const studyData = () => records.get(node("steering-study").value);
const begin = () => pair.arms.native.begin_ms;
const limit = () => pair.arms.native.end_ms;
const sample = (rows, clock) => rows[lowerIndex(rows, clock)];

function options(id, items, preferred) {
  const field = node(id);
  const active = preferred ?? field.value;
  field.replaceChildren(...items.map(([key, label]) => new Option(label, key)));
  if (items.some(([key]) => String(key) === String(active))) field.value = active;
}

function translate() {
  document.documentElement.lang = labels === english ? "en" : "zh-CN";
  document.title = `AntWorld · ${t("title")}`;
  document.querySelectorAll("[data-steering]").forEach(el => { el.textContent = t(el.dataset.steering); });
  node("steering-language").textContent = t("otherLanguage");
  node("steering-language").disabled = !chinese;
  options("steering-study", [...records.keys()].map(key => [key, t(key)]));
  options("steering-view", ["close", "full"].map(key => [key, t(key)]));
}

function pause() {
  playing = false;
  cancelAnimationFrame(handle);
  previousTick = null;
}

function seek(time) {
  pause();
  clipEnd = null;
  stamp = Math.max(begin(), Math.min(time, limit()));
  paint();
}

function button(parent, label, time) {
  if (time == null) return;
  const item = document.createElement("button");
  item.type = "button";
  item.textContent = t(label);
  item.addEventListener("click", () => {
    if (time-begin()>12000) node("steering-view").value = "full";
    seek(time);
  });
  parent.append(item);
}

function directionCells(card) {
  card.querySelector(".steer-local").hidden = !studyData().shared;
  const target = card.querySelector(".steer-directions");
  return directions.map((key, i) => {
    const box = document.createElement("div");
    const name = document.createElement("span");
    const score = document.createElement("strong");
    const signal = document.createElement("small");
    name.textContent = `${arrows[i]} ${t(key)}`;
    box.append(name, score, signal);
    target.append(box);
    return { box, score, signal };
  });
}

function boards() {
  cards = ["left", "right"].map((side, index) => {
    const key = node(`steering-${side}`).value;
    const arm = pair.arms[key];
    const card = node("steering-panel").content.firstElementChild.cloneNode(true);
    card.querySelector("h2").textContent = t(key);
    card.querySelector(".steer-worker").textContent = `${t("worker")} #${arm.worker}`;
    card.querySelectorAll("[data-steering]").forEach(el => { el.textContent = t(el.dataset.steering); });
    const jumps = card.querySelector(".steer-jumps");
    if (studyData().shared) {
      const first = arm.reviews[0];
      button(jumps, "firstReview", first?.time_ms);
      if (first?.move_committed)
        button(jumps, "firstMove", arm.events.find(fact => fact.id === first.move_fact)?.time_ms);
    } else button(jumps, "response", arm.reviews.find(review => review.cue_seen)?.time_ms);
    button(jumps, "collect", arm.events.find(fact => fact.kind === "FoodCollected")?.time_ms);
    if (studyData().shared) button(jumps, "firstIntake", arm.events.find(fact => fact.kind === "CargoIngested")?.time_ms);
    button(jumps, "deliver", arm.events.find(fact => fact.kind === "FoodDelivered")?.time_ms);
    button(jumps, "end", arm.end_ms);
    return {
      card, arm, map: card.querySelector("canvas"), color: index ? "#ffd287" : "#9df0bc",
      action: card.querySelector(".steer-action"), source: card.querySelector(".steer-source"),
      picked: card.querySelector(".steer-picked"), intake: card.querySelector(".steer-intake"),
      depot: card.querySelector(".steer-depot"), depth: card.querySelector(".steer-depth"),
      admission: card.querySelector(".steer-admission"), cells: studyData().shared ? directionCells(card) : [],
      motion: arm.events.filter(fact => fact.kind === "Moved"),
    };
  });
  node("steering-boards").replaceChildren(...cards.map(item => item.card));
}

function open(keepClock = false, preference = {}) {
  pause();
  clipEnd = null;
  const data = studyData();
  const seeds = [...new Map(data.pairs.map(record => [record.seed, record.layout]))];
  options("steering-seed", seeds.map(([seed, layout]) => [seed, `${seed} · ${t(layout)}`]), preference.seed);
  const forSeed = data.pairs.filter(row => row.seed === Number(node("steering-seed").value));
  options("steering-condition", forSeed.map(row => [row.condition, t(row.condition)]), preference.condition);
  pair = forSeed.find(row => row.condition === node("steering-condition").value);
  setText(node("steering-note"), t(data.shared ? "sharedNote" : "metadata"));
  const branch = data.shared ? "neural-worker-shared-steering" : "neural-worker-native-steering";
  const report = data.shared ? "SHARED_STEERING_RESULTS.md" : "STEERING_RESULTS.md";
  node("steering-report").href = `https://github.com/Aquaticfuller/AntWorld/blob/codex/${branch}/research/neural_worker/native_nest/${report}`;
  const policies = Object.keys(pair.arms).map(key => [key, t(key)]);
  options("steering-left", policies, node("steering-left").value || "rule");
  options("steering-right", policies, node("steering-right").value || "mlp");
  boards();
  node("steering-time").max = limit() - begin();
  stamp = keepClock ? Math.min(limit(), Math.max(begin(), stamp)) : begin();
  paint();
}

function motionAt(track, clock, first) {
  const upcoming = track[lowerIndex(track, clock) + 1];
  const prior = sample(track, clock);
  const from = prior?.position_m ?? first;
  const angle = step => Math.atan2(step.position_m[2] - step.from_m[2], step.position_m[0] - step.from_m[0]);
  let heading = prior ? angle(prior) : track[0] ? angle(track[0]) : 0;
  if (!upcoming || !(upcoming.start_ms <= clock)) return [from, heading];
  if (clock < upcoming.translate_ms && upcoming.translate_ms > upcoming.start_ms) {
    const target = angle(upcoming);
    const turn = Math.atan2(Math.sin(target - heading), Math.cos(target - heading));
    const portion = (clock - upcoming.start_ms) / (upcoming.translate_ms - upcoming.start_ms);
    return [upcoming.from_m, heading + turn * portion];
  }
  heading = angle(upcoming);
  const fraction = (clock - upcoming.translate_ms) / (upcoming.time_ms - upcoming.translate_ms);
  return [upcoming.from_m.map((part, axis) => part + fraction * (upcoming.position_m[axis] - part)), heading];
}

function extent() {
  const native = pair.arms.native;
  const full = node("steering-view").value === "full";
  const points = [native.start_m, native.nest_m];
  if (full) points.push(...introduced(native).map(item => item.position_m));
  else if (pair.condition === "cue" || pair.condition === "paired-cue" || pair.condition === "paired-mirror")
    points.push(native.cue_m);
  else if (pair.condition === "competition") points.push(...introduced(native).map(item => item.position_m));
  for (const {motion} of cards) {
    const shown = full ? motion : motion.filter(step => step.time_ms - begin() <= 12000);
    points.push(...shown.map(step => step.position_m));
  }
  const xs = points.map(p => p[0]);
  const zs = points.map(p => p[2]);
  return [Math.min(...xs), Math.max(...xs), Math.min(...zs), Math.max(...zs)];
}

const introduced = arm => arm.introduced_sources ?? [{ id: arm.cue_id, position_m: arm.cue_m }];

function ant(g, x, y, heading, color, dead) {
  g.save();
  g.translate(x, y);
  g.fillStyle = "#132522";
  g.strokeStyle = color;
  g.lineWidth = 1.5;
  g.beginPath(); g.arc(0, 0, 14, 0, Math.PI * 2); g.fill(); g.stroke();
  g.rotate(heading);
  g.fillStyle = color;
  if (dead) {
    g.beginPath(); g.moveTo(-5,-5); g.lineTo(5,5); g.moveTo(-5,5); g.lineTo(5,-5); g.stroke();
  } else {
    g.beginPath();
    for (const side of [-1,1]) {
      for (const center of [-2,0,2]) {
        g.moveTo(center,0); g.lineTo(center-2,side*4); g.lineTo(center-4,side*6);
      }
      g.moveTo(5,0); g.lineTo(9,side*4); g.lineTo(11,side*3);
    }
    g.stroke();
    g.beginPath();
    for (const [center,rx,ry] of [[-5,4,2.8],[0,2.5,1.7],[5,2.7,2.2]]) {
      g.moveTo(center+rx,0); g.ellipse(center,0,rx,ry,0,0,Math.PI*2);
    }
    g.fill();
  }
  g.restore();
}

function draw(entry, box, where, heading, dead) {
  const {map, arm, color, motion} = entry;
  const width = map.clientWidth;
  const height = map.clientHeight;
  const ratio = Math.min(2, window.devicePixelRatio || 1);
  if (map.width !== Math.round(width * ratio) || map.height !== Math.round(height * ratio)) {
    map.width = Math.round(width * ratio);
    map.height = Math.round(height * ratio);
  }
  const g = map.getContext("2d");
  if (!g) return;
  g.setTransform(ratio,0,0,ratio,0,0);
  const [left,right,top,bottom] = box;
  const scale = Math.min(Math.max(1,width-74)/Math.max(.055,right-left), Math.max(1,height-76)/Math.max(.048,bottom-top));
  const project = p => [width/2+(p[0]-(left+right)/2)*scale, height/2+(p[2]-(top+bottom)/2)*scale];
  const gridM = scale * .01 < 16 ? .02 : .01;
  const grid = gridM * scale;
  const anchor = project([0,0,0]);
  g.fillStyle = "#172b24";
  g.fillRect(0,0,width,height);
  g.strokeStyle = "#315046";
  g.lineWidth = 1;
  g.beginPath();
  for (let x=anchor[0]%grid; x<width; x+=grid) { g.moveTo(x,0); g.lineTo(x,height); }
  for (let y=anchor[1]%grid; y<height; y+=grid) { g.moveTo(0,y); g.lineTo(width,y); }
  g.stroke();
  const [nx,ny] = project(arm.nest_m);
  g.strokeStyle = "#76988a";
  g.beginPath(); g.arc(nx,ny,7,0,Math.PI*2); g.stroke();
  for (const source of arm.initial_sources) {
    if (source.position_m[1]<0) continue;
    g.fillStyle = source.mass_ug[2] === amount(source) ? "#65b8d7" : "#b6a476";
    g.beginPath(); g.arc(...project(source.position_m),4,0,Math.PI*2); g.fill();
  }
  if (stamp>=arm.cue_ms) {
    for (const source of introduced(arm)) {
      const [x,y] = project(source.position_m);
      g.fillStyle = "#ffd36f";
      g.beginPath(); g.moveTo(x,y-8); g.lineTo(x+8,y); g.lineTo(x,y+8); g.lineTo(x-8,y); g.closePath(); g.fill();
      if (stamp-arm.cue_ms<3000) {
        g.strokeStyle = "#ffde98";
        g.beginPath(); g.arc(x,y,16+(stamp-arm.cue_ms)/380,0,Math.PI*2); g.stroke();
      }
    }
  }
  g.strokeStyle = color;
  g.lineWidth = 2.3;
  g.lineCap = "round";
  g.beginPath();
  for (const move of motion) {
    if (move.time_ms>stamp) break;
    g.moveTo(...project(move.from_m)); g.lineTo(...project(move.position_m));
  }
  g.stroke();
  const [x,y] = project(where);
  if (x>=0 && y>=0 && x<=width && y<=height) {
    ant(g,x,y,heading,color,dead);
    g.fillStyle = "#f6f9ed";
    g.font = "600 12px system-ui";
    g.fillText(`#${arm.worker}`, x+(x+62 < width ? 19 : -57), y-7);
  } else {
    g.fillStyle = "#e6f1e6";
    g.font = "13px system-ui";
    g.fillText(t("outside"), 12, height-41);
  }
  g.strokeStyle = "#d5e6dc";
  g.beginPath(); g.moveTo(15,height-15); g.lineTo(15+grid,height-15); g.stroke();
  g.fillStyle = "#d5e6dc";
  g.font = "11px system-ui";
  g.fillText(`${gridM*1000} mm`,15,height-20);
}

function setText(element, value) {
  if (element.textContent !== value) element.textContent = value;
}

function paintScores(entry, review) {
  const mode = review?.controller;
  setText(entry.admission, t(mode === "shared" ? "sharedScore" : mode ?? "noScores"));
  for (const [i, {box, score, signal}] of entry.cells.entries()) {
    const legal = Boolean(review?.legal & (1 << i));
    box.classList.toggle("is-selected", review?.selected === i);
    box.classList.toggle("is-blocked", Boolean(review) && !legal);
    const inputs = review?.edge_inputs[i];
    const value = review?.scores[i];
    setText(score, value != null ? value.toFixed(3) : !review || legal ? "—" : t("unavailableStep"));
    setText(signal, inputs && legal
      ? `${t("foodSignal")} ${(inputs[0]/1024).toFixed(2)} · ${t("trailSignal")} ${(inputs[1]/1024).toFixed(2)}` : "");
  }
}

function paint() {
  if (!pair) return;
  const shared = pair.arms.native;
  const nearby = !["sham", "paired-steady"].includes(pair.condition);
  const sourceIds = new Set(introduced(shared).map(item => item.id));
  const time = Math.round(stamp - begin());
  node("steering-time").value = time;
  setText(node("steering-clock"), seconds(time));
  setText(node("steering-play"), t(playing ? "pause" : "play"));
  const phase = stamp < shared.cue_ms ? "nearBefore" : stamp <= shared.shared_leg_end_ms ? "waiting" : "after";
  setText(node("steering-boundary"), t(phase));
  const box = extent();
  for (const entry of cards) {
    const {arm, motion} = entry;
    const current = sample(arm.reviews, stamp);
    const facts = arm.events.slice(0, lowerIndex(arm.events, stamp)+1);
    const dead = facts.some(fact => fact.kind === "AntDied");
    const firstCollection = facts.find(fact => fact.kind === "FoodCollected");
    const seen = review => review.sensed ? review.sensed.some(([source]) => sourceIds.has(source)) : review.cue_seen;
    const firstCue = arm.reviews.find(item => seen(item) && item.time_ms<=stamp);
    const outcome = current && facts.find(fact => fact.id === current.move_fact);
    const movement = outcome?.kind === "Moved" ? "moved" : outcome?.kind === "ActionRejected" ? "rejected" : "pending";
    const [where, heading] = motionAt(motion, stamp, arm.start_m);
    let action = current ? `${t(seen(current) ? "seen" : "notSeen")} · ${t("chose")} ${t(directions[current.selected])} · ${t(movement)}` : t("noReview");
    if (dead) action = t("died");
    else if (stamp>=limit() && !firstCollection) action = t("none");
    setText(entry.action, action);
    setText(entry.source, firstCue ? `${t("seen")} · +${seconds(firstCue.time_ms-begin())}` :
      stamp>=arm.cue_ms ? t(nearby ? "cue" : "sham") : t("surface"));
    const mass = (kind, check = () => true) => facts.filter(fact => fact.kind === kind && check(fact)).reduce((sum, fact) => sum+amount(fact), 0);
    setText(entry.picked, `${mass("FoodCollected", fact => sourceIds.has(fact.resource))} µg`);
    setText(entry.intake, `${mass("CargoIngested")} µg`);
    setText(entry.depot, `${mass("FoodDelivered")} µg`);
    setText(entry.depth, `${(where[1]*1000).toFixed(1)} mm`);
    if (entry.cells.length) paintScores(entry,current);
    draw(entry,box,where,heading,dead);
  }
}

function tick(now) {
  const stop = clipEnd ?? limit();
  if (previousTick != null)
    stamp = Math.min(stop, stamp + (now-previousTick)*Number(node("steering-speed").value));
  previousTick = now;
  if (stamp >= stop) { pause(); clipEnd = null; paint(); return; }
  paint();
  handle = requestAnimationFrame(tick);
}

async function boot() {
  const response = async path => {
    const loaded = await fetch(path);
    if (!loaded.ok) throw new Error(`HTTP ${loaded.status}`);
    if (path.endsWith(".gz"))
      return new Response(loaded.body.pipeThrough(new DecompressionStream("gzip"))).json();
    return loaded.json();
  };
  const [locale, ...data] = await Promise.allSettled([response("zh-CN.json"), ...studies.map(([, path]) => response(path))]);
  chinese = locale.status === "fulfilled" ? Object.fromEntries(Object.keys(english)
    .map(key => [key, locale.value[`steering.${key}`] ?? english[key]])) : null;
  if (chinese) labels = chinese;
  data.forEach((result, index) => {
    if (result.status !== "fulfilled" || result.value.schema !== "antworld.native-steering.replay.v1") return;
    const loaded = result.value;
    const complete = loaded.pairs.filter(row => row.status == null || row.status === "COMPLETED");
    if (complete.length) records.set(studies[index][0], { ...loaded, pairs: complete });
  });
  translate();
  if (!records.size) { setText(node("steering-status"), t("unavailable")); return; }
  const query = new URLSearchParams(location.search);
  const selected = query.get("study");
  node("steering-study").value = records.has(selected) ? selected : records.has("shared") ? "shared" : records.keys().next().value;
  node("steering-status").hidden = true;
  node("steering-workspace").hidden = false;
  open(false, { seed: query.get("seed"), condition: query.get("condition") });
  node("steering-language").addEventListener("click", () => { labels = labels === english ? chinese : english; translate(); open(true); });
  for (const id of ["study","seed","condition"]) node(`steering-${id}`).addEventListener("change", () => open());
  node("steering-view").addEventListener("change", paint);
  for (const side of ["left","right"]) node(`steering-${side}`).addEventListener("change", () => { boards(); paint(); });
  node("steering-time").addEventListener("input", () => seek(begin()+Number(node("steering-time").value)));
  node("steering-cue").addEventListener("click", () => seek(pair.arms.native.cue_ms));
  node("steering-play").addEventListener("click", () => {
    if (playing) pause();
    else {
      if (stamp>=limit()) stamp = begin();
      playing = true;
      handle = requestAnimationFrame(tick);
    }
    paint();
  });
  node("steering-restart").addEventListener("click", () => {
    seek(begin());
    node("steering-view").value = "close";
    node("steering-speed").value = "1";
    clipEnd = Math.min(begin()+12000,limit());
    playing = true;
    handle = requestAnimationFrame(tick);
    paint();
  });
  window.addEventListener("resize", paint);
}

boot();
