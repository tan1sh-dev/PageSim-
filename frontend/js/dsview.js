// Draws the replacement policy's own data structure from the state line the
// C backend reports after every step (queue, stack, list, circle, heap, bits).
import { h, s } from "./ui.js";

function parse(state) {
  const [head, extra] = state.split(" | ");
  const colon = head.indexOf(":");
  const tokens = head.slice(colon + 1).trim().split(/\s+/).filter(Boolean);
  return { label: head.slice(0, colon), tokens, extra };
}

const empty = () => h("p", { class: "ds-caption", text: "Memory is empty: no page has been loaded yet." });

export function renderDS(alg, state) {
  if (!state) return empty();
  const { tokens } = parse(state);
  if (!tokens.length) return empty();
  switch (alg) {
    case "fifo": return queue(tokens);
    case "lru_stack": return stack(tokens);
    case "lru": return list(tokens);
    case "clock":
    case "eclock": return ring(tokens, alg === "eclock");
    case "opt":
    case "lfu":
    case "mfu": return heap(alg, tokens);
    case "aging": return aging(tokens);
    default: return h("p", { class: "mono", text: state });
  }
}

function queue(tokens) {
  return h("div", {},
    h("p", { class: "ds-caption", text: "Circular queue. New pages join at the rear; the front page is the next victim. Hits change nothing." }),
    h("div", { class: "chips" },
      h("span", { class: "end", text: "front" }),
      tokens.map((t, i) => h("span", { class: `chip${i === 0 ? " hot" : ""}` }, t)),
      h("span", { class: "end", text: "rear" })));
}

function stack(tokens) {
  return h("div", {},
    h("p", { class: "ds-caption", text: "Stack. A referenced page is pulled out and pushed on top, so the bottom is the least recently used page: the next victim." }),
    h("div", { class: "chips" },
      h("div", { class: "vstack", "aria-label": "Stack from top to bottom" },
        tokens.map((t, i) => h("span", { class: `chip${i === tokens.length - 1 ? " hot" : ""}` }, t))),
      h("div", { class: "vstack", style: "justify-content:space-between;align-self:stretch" },
        h("span", { class: "end", text: "← top (most recent)" }),
        h("span", { class: "end", text: "← bottom (next victim)" }))));
}

function list(tokens) {
  return h("div", {},
    h("p", { class: "ds-caption", text: "Doubly linked list, most recent first. A hash map points straight at each page's node, so moving it to the front is O(1). The tail is the next victim." }),
    h("div", { class: "chips" },
      h("span", { class: "end", text: "head (MRU)" }),
      tokens.flatMap((t, i) => [
        i ? h("span", { class: "link", "aria-hidden": "true", text: "⇄" }) : null,
        h("span", { class: `chip${i === tokens.length - 1 ? " hot" : ""}` }, t),
      ]),
      h("span", { class: "end", text: "tail (LRU)" })));
}

function ring(tokens, enhanced) {
  // tokens: "7(r=1)" or "7(1,0)"; the first one is under the hand.
  const nodes = tokens.map((t) => {
    const m = t.match(/^(\d+)\((?:r=)?(\d)(?:,(\d))?\)$/);
    return m ? { page: m[1], r: m[2], m: m[3] } : { page: t, r: "?" };
  });
  const W = 380, H = 340, cx = W / 2, cy = H / 2, R = Math.min(110, 40 + nodes.length * 12);
  const svg = s("svg", { class: "ds-svg", viewBox: `0 0 ${W} ${H}`, role: "img", "aria-label": `Clock with ${nodes.length} frames; the hand points at page ${nodes[0].page}` });
  svg.append(s("circle", { cx, cy, r: R, fill: "none", stroke: "var(--line)", "stroke-width": 2 }));
  nodes.forEach((n, i) => {
    const a = -Math.PI / 2 + (i / nodes.length) * Math.PI * 2;
    const x = cx + R * Math.cos(a), y = cy + R * Math.sin(a);
    if (i === 0) {
      svg.append(s("line", { x1: cx, y1: cy, x2: cx + (R - 30) * Math.cos(a), y2: cy + (R - 30) * Math.sin(a), stroke: "var(--fault)", "stroke-width": 4, "stroke-linecap": "round" }));
      svg.append(s("circle", { cx, cy, r: 6, fill: "var(--fault)" }));
    }
    svg.append(s("circle", { cx: x, cy: y, r: 24, fill: "var(--sheet)", stroke: i === 0 ? "var(--fault)" : "var(--ink)", "stroke-width": 2.5 }));
    svg.append(s("text", { x, y: y + 6, "text-anchor": "middle", "font-size": 18, "font-weight": 800 }, n.page));
    const bits = enhanced ? `r${n.r} m${n.m}` : `r=${n.r}`;
    // bits sit just outside the circle, away from the hand
    const lx = cx + (R + 46) * Math.cos(a), ly = cy + (R + 46) * Math.sin(a) + 4;
    svg.append(s("text", { x: lx, y: ly, "text-anchor": "middle", "font-size": 12, fill: n.r === "1" ? "var(--hit)" : "var(--muted)" }, bits));
  });
  return h("div", {},
    h("p", {
      class: "ds-caption",
      text: enhanced
        ? "Circular linked list with (reference, modify) bits. The hand looks for (0,0) first, then (0,1), clearing reference bits as it passes."
        : "Circular linked list. The hand skips pages whose reference bit is 1 (clearing it: their second chance) and evicts the first page with r = 0.",
    }),
    svg);
}

function heap(alg, tokens) {
  // opt tokens "7@t18" / "7@never"; lfu/mfu tokens "7:2". Array order = heap order.
  const items = tokens.map((t) => {
    if (alg === "opt") {
      const [page, when] = t.split("@");
      return { page, key: when === "never" ? "never" : `next ${when}` };
    }
    const [page, count] = t.split(":");
    return { page, key: `used ${count}×` };
  });
  const levels = Math.floor(Math.log2(items.length)) + 1;
  const W = 420, rowH = 70, H = levels * rowH + 10;
  const pos = (i) => {
    const lv = Math.floor(Math.log2(i + 1));
    const idx = i + 1 - 2 ** lv;
    return { x: ((idx + 0.5) / 2 ** lv) * W, y: 34 + lv * rowH };
  };
  const svg = s("svg", { class: "ds-svg", viewBox: `0 0 ${W} ${H}`, role: "img", "aria-label": `Heap with root page ${items[0].page}` });
  items.forEach((_, i) => {
    if (!i) return;
    const a = pos(i), b = pos(Math.floor((i - 1) / 2));
    svg.append(s("line", { x1: a.x, y1: a.y, x2: b.x, y2: b.y, stroke: "var(--line)", "stroke-width": 2 }));
  });
  items.forEach((it, i) => {
    const p = pos(i);
    svg.append(s("circle", { cx: p.x, cy: p.y, r: 21, fill: "var(--sheet)", stroke: i ? "var(--ink)" : "var(--fault)", "stroke-width": 2.5 }));
    svg.append(s("text", { x: p.x, y: p.y + 6, "text-anchor": "middle", "font-size": 17, "font-weight": 800 }, it.page));
    svg.append(s("text", { x: p.x, y: p.y + 36, "text-anchor": "middle", "font-size": 11, fill: "var(--muted)" }, it.key));
  });
  const caption = {
    opt: "Max-heap keyed on when each page is next needed. The root is used farthest in the future (or never), so it is the victim.",
    lfu: "Min-heap keyed on use count. The root has the fewest uses (oldest wins a tie), so it is the victim.",
    mfu: "Max-heap keyed on use count. The root has the most uses, so it is the victim.",
  }[alg];
  return h("div", {}, h("p", { class: "ds-caption", text: caption }), svg);
}

function aging(tokens) {
  const rows = tokens.map((t) => t.split(":"));
  let min = 0;
  rows.forEach(([, bits], i) => {
    if (parseInt(bits, 2) < parseInt(rows[min][1], 2)) min = i;
  });
  return h("div", {},
    h("p", { class: "ds-caption", text: "8-bit history per page. Each reference shifts every counter right and drops the reference bit in on the left. The smallest number is the victim." }),
    h("div", { class: "bits" },
      rows.map(([page, bits], i) => [
        h("span", { class: "p", style: i === min ? "color:var(--fault)" : null }, `${page}`),
        [...bits].map((b) => h("span", { class: `b${b === "1" ? " on" : ""}` }, b)),
      ])));
}
