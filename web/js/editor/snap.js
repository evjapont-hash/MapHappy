// Snapping on the stage: a dragged corner or point jumps onto another surface's corners and edges or the stage's
// edges and centre lines when it comes close; a dragged surface lines up its corners and middle with theirs.
// Everything is in the stage's 0..1 coordinates; `px` = { w, h }, the stage's size on screen, so the reach is in pixels.
// (No DOM in here: tested on its own.)

export const SNAP_PX = 8;

// What can be snapped to: points (corners, the stage's centre...), segments (edges, the stage's borders and centre
// lines), and for moving whole surfaces the x and y lines through those points.
export function targetsFor(outlines, stage = true) {
  const points = [], segments = [];
  for (const o of outlines) {
    const pts = o.points;
    points.push(...(o.corners || pts));
    if (pts.length > 1) for (let i = 0; i < pts.length - (o.closed === false ? 1 : 0); i++) segments.push([pts[i], pts[(i + 1) % pts.length]]);
    if (o.center) points.push(o.center);
  }
  if (stage) {
    const c = (x, y) => ({ x, y });
    points.push(c(0, 0), c(1, 0), c(1, 1), c(0, 1), c(0.5, 0), c(1, 0.5), c(0.5, 1), c(0, 0.5), c(0.5, 0.5));
    segments.push([c(0, 0), c(1, 0)], [c(1, 0), c(1, 1)], [c(1, 1), c(0, 1)], [c(0, 1), c(0, 0)], [c(0.5, 0), c(0.5, 1)], [c(0, 0.5), c(1, 0.5)]);
  }
  return { points, segments, xs: points.map(p => p.x), ys: points.map(p => p.y) };
}

const dist = (a, b, px) => Math.hypot((a.x - b.x) * px.w, (a.y - b.y) * px.h);
function closestOnSegment(p, [a, b], px) {
  const ex = (b.x - a.x) * px.w, ey = (b.y - a.y) * px.h, len2 = ex * ex + ey * ey;
  const t = len2 < 1e-12 ? 0 : Math.max(0, Math.min(1, ((p.x - a.x) * px.w * ex + (p.y - a.y) * px.h * ey) / len2));
  return { x: a.x + (b.x - a.x) * t, y: a.y + (b.y - a.y) * t };
}

// A dragged point: onto the nearest corner if one is in reach (corners win), else onto the nearest edge.
// Returns { p, guide } (guide = what it snapped to, to draw) or { p } unchanged.
export function snapPoint(p, targets, px, reach = SNAP_PX) {
  let best = null, bd = reach;
  for (const q of targets.points) { const d = dist(p, q, px); if (d < bd) { bd = d; best = { p: { x: q.x, y: q.y }, guide: { point: q } }; } }
  if (best) return best;
  bd = reach;
  for (const s of targets.segments) { const q = closestOnSegment(p, s, px), d = dist(p, q, px); if (d < bd) { bd = d; best = { p: q, guide: { segment: s } }; } }
  return best || { p };
}

// A dragged group of surfaces (`points` = their corners and middles where they would be now): the smallest nudge in x
// and in y that lines one of them up with a target. Returns { dx, dy, guides: [{ x } | { y }] }.
export function snapMove(points, targets, px, reach = SNAP_PX) {
  const axis = (key, scale) => {
    let best = null;
    for (const p of points) for (const t of key === 'x' ? targets.xs : targets.ys) {
      const d = (t - p[key]) * scale;
      if (Math.abs(d) < reach && (!best || Math.abs(d) < Math.abs(best.d))) best = { d, at: t };
    }
    return best;
  };
  const bx = axis('x', px.w), by = axis('y', px.h), guides = [];
  if (bx) guides.push({ x: bx.at });
  if (by) guides.push({ y: by.at });
  return { dx: bx ? bx.d / px.w : 0, dy: by ? by.d / px.h : 0, guides };
}
