// Hand-rolled SVG charts: no library, so the page works offline.
import { h, s } from "./ui.js";

function niceStep(range, target) {
  const raw = range / Math.max(1, target);
  const mag = 10 ** Math.floor(Math.log10(raw || 1));
  const norm = raw / mag;
  return (norm <= 1 ? 1 : norm <= 2 ? 2 : norm <= 5 ? 5 : 10) * mag;
}

/**
 * Line chart.
 *  xs: x values (shared by all series)
 *  series: [{key, name, values, color, dash, width}]
 *  markers: [{x, label}] vertical dashed lines
 *  band: {from, to} shaded x-range
 */
export function lineChart({
  xs, series, xLabel, yLabel, yFmt = (v) => String(v), xFmt = (v) => String(v),
  yMin = 0, yMax, logY = false, markers = [], band = null, width = 760, height = 340, title,
}) {
  const m = { l: 62, r: 20, t: 18, b: 52 };
  const W = width - m.l - m.r;
  const H = height - m.t - m.b;
  const all = series.flatMap((se) => se.values).filter((v) => Number.isFinite(v));
  let lo = logY ? Math.max(1e-9, Math.min(...all)) : yMin;
  let hi = yMax ?? Math.max(...all, lo + 1);
  if (logY) {
    lo = 10 ** Math.floor(Math.log10(lo));
    hi = 10 ** Math.ceil(Math.log10(hi));
  } else {
    hi = Math.ceil(hi / niceStep(hi - lo, 5)) * niceStep(hi - lo, 5);
  }
  const x0 = Math.min(...xs);
  const x1 = Math.max(...xs);
  const X = (x) => m.l + (x1 === x0 ? W / 2 : ((x - x0) / (x1 - x0)) * W);
  const Y = (v) => {
    if (logY) return m.t + H - ((Math.log10(v) - Math.log10(lo)) / (Math.log10(hi) - Math.log10(lo))) * H;
    return m.t + H - ((v - lo) / (hi - lo || 1)) * H;
  };

  const svg = s("svg", { class: "chart", viewBox: `0 0 ${width} ${height}`, role: "img", "aria-label": title || yLabel });
  if (title) svg.append(s("title", {}, title));

  if (band) {
    svg.append(s("rect", { class: "band", x: X(band.from), y: m.t, width: Math.max(0, X(band.to) - X(band.from)), height: H }));
  }

  // y grid
  const yt = [];
  if (logY) for (let v = lo; v <= hi * 1.0001; v *= 10) yt.push(v);
  else for (let v = lo, st = niceStep(hi - lo, 5); v <= hi + 1e-9; v += st) yt.push(v);
  for (const v of yt) {
    svg.append(s("line", { class: "gridline", x1: m.l, x2: m.l + W, y1: Y(v), y2: Y(v) }));
    svg.append(s("text", { x: m.l - 8, y: Y(v) + 4, "text-anchor": "end" }, yFmt(v)));
  }
  // x ticks: every value if few, else spaced
  const every = Math.ceil(xs.length / 14);
  xs.forEach((x, i) => {
    if (i % every && i !== xs.length - 1) return;
    svg.append(s("text", { x: X(x), y: m.t + H + 18, "text-anchor": "middle" }, xFmt(x)));
  });
  svg.append(s("line", { class: "axis", x1: m.l, x2: m.l + W, y1: m.t + H, y2: m.t + H }));
  svg.append(s("line", { class: "axis", x1: m.l, x2: m.l, y1: m.t, y2: m.t + H }));
  svg.append(s("text", { class: "axis-title", x: m.l + W / 2, y: height - 8, "text-anchor": "middle" }, xLabel));
  svg.append(s("text", { class: "axis-title", x: 14, y: m.t + H / 2, "text-anchor": "middle", transform: `rotate(-90 14 ${m.t + H / 2})` }, yLabel));

  for (const mk of markers) {
    const style = mk.color ? `stroke:${mk.color};fill:${mk.color}` : null;
    svg.append(s("line", { class: "marker-line", style, x1: X(mk.x), x2: X(mk.x), y1: m.t, y2: m.t + H }));
    const ty = mk.bottom ? m.t + H - 8 - (mk.row || 0) * 16 : m.t + 14 + (mk.row || 0) * 16;
    svg.append(s("text", { class: "marker-text", style: mk.color ? `fill:${mk.color}` : null, x: X(mk.x) + 6, y: ty }, mk.label));
  }

  const groups = new Map();
  for (const se of series) {
    const g = s("g", { "data-key": se.key });
    const pts = xs.map((x, i) => [X(x), Y(se.values[i])]).filter(([, y]) => Number.isFinite(y));
    g.append(s("path", {
      class: "series",
      d: pts.map(([x, y], i) => `${i ? "L" : "M"}${x.toFixed(1)},${y.toFixed(1)}`).join(""),
      stroke: se.color,
      "stroke-dasharray": se.dash || null,
      "stroke-width": se.width || null,
    }));
    xs.forEach((x, i) => {
      const v = se.values[i];
      if (!Number.isFinite(v)) return;
      g.append(s("circle", { class: "dot", cx: X(x), cy: Y(v), r: 4, fill: se.color },
        s("title", {}, `${se.name}: ${xFmt(x)} → ${yFmt(v)}`)));
    });
    groups.set(se.key, g);
    svg.append(g);
  }

  return {
    el: svg,
    setVisible(key, on) {
      groups.get(key)?.classList.toggle("dim", !on);
    },
  };
}

/** Pill buttons that fade a series in or out. */
export function seriesToggles(series, chart, initiallyOn = () => true) {
  const wrap = h("div", { class: "series-toggles", role: "group", "aria-label": "Show or hide lines" });
  for (const se of series) {
    const on = initiallyOn(se);
    chart.setVisible(se.key, on);
    const b = h("button", {
      type: "button",
      "aria-pressed": String(on),
      onclick: () => {
        const next = b.getAttribute("aria-pressed") !== "true";
        b.setAttribute("aria-pressed", String(next));
        chart.setVisible(se.key, next);
      },
    }, h("i", { style: `background:${se.color}` }), se.name);
    wrap.append(b);
  }
  return wrap;
}

export const algColor = (key) => `var(--c-${key})`;
