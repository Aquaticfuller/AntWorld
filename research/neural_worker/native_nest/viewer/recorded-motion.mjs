const MAX_JOIN_GAP_MS = 250;
const MAX_CLIP_MS = 6000;
const MAX_STEPS = 12;

export function lowerIndex(values, clock, field = "time_ms") {
  let lo = 0;
  let hi = values.length;
  while (lo < hi) {
    const middle = (lo + hi) >>> 1;
    if (values[middle][field] <= clock) lo = middle + 1;
    else hi = middle;
  }
  return lo - 1;
}

export function positionAt(motions, observed, frameTime, clock) {
  if (!motions?.length) return observed;
  const step = motions[lowerIndex(motions, clock, "start_ms")];
  if (!step || step.end_ms <= frameTime) return observed;
  if (clock >= step.end_ms) return step.to_m;
  const progress = (clock - step.start_ms) / (step.end_ms - step.start_ms);
  return step.from_m.map((part, axis) => part + (step.to_m[axis] - part) * progress);
}

export function recordedWalk(motions, clock, factId, beforeEvent = false) {
  const timed = (motions || []).filter((step) => step.end_ms > step.start_ms);
  if (!timed.length) return null;
  const prior = lowerIndex(timed, clock, "end_ms");
  const exact = factId == null ? -1 : timed.findIndex((step) => String(step.fact_id) === String(factId));
  const nearEvent = beforeEvent && prior >= 0 && clock - timed[prior].end_ms <= 5000;
  const anchor = exact >= 0 ? exact : nearEvent ? prior : Math.min(prior + 1, timed.length - 1);
  let first = anchor;
  let last = anchor;
  const connected = (left, right) => right.start_ms >= left.end_ms && right.start_ms - left.end_ms <= MAX_JOIN_GAP_MS &&
    left.to_m.every((part, axis) => part === right.from_m[axis]);
  while (first > 0 && anchor - first + 1 < MAX_STEPS &&
      timed[anchor].end_ms - timed[first - 1].start_ms <= MAX_CLIP_MS && connected(timed[first - 1], timed[first])) {
    first--;
  }
  if (!nearEvent && exact < 0) {
    while (last + 1 < timed.length && last - first + 1 < MAX_STEPS &&
        timed[last + 1].end_ms - timed[first].start_ms <= MAX_CLIP_MS && connected(timed[last], timed[last + 1])) {
      last++;
    }
  }

  const steps = timed.slice(first, last + 1);
  const start = steps[0].start_ms;
  const end = steps.at(-1).end_ms;
  const points = steps.flatMap((step) => [step.from_m, step.to_m]);
  const min = [0, 1, 2].map((axis) => Math.min(...points.map((p) => p[axis])));
  const max = [0, 1, 2].map((axis) => Math.max(...points.map((p) => p[axis])));
  const distance = steps.reduce((sum, step) => sum + Math.hypot(...step.to_m.map((part, axis) => part - step.from_m[axis])), 0);
  return {steps, start, end, distance, center: min.map((part, axis) => (part + max[axis]) / 2),
    span: max.map((part, axis) => part - min[axis]), slowdown: end - start < 500 ? 8 : end - start < 2000 ? 4 : 2};
}
