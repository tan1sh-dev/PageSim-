// Step-through view: the frame ledger, playback, and the live data structure.
import { api, isAbort } from "../api.js";
import { renderDS } from "../dsview.js";
import { TEXTBOOK, refsInput } from "../refs.js";
import { field, fmt, h, selectEl, statusLine, stepper, viewHead } from "../ui.js";

const LEDGER_MAX = 400;

export default {
  id: "simulate",
  label: "Step through",
  title: "Step through an algorithm",

  mount(root, params, ctx) {
    const st = {
      alg: params.alg || ctx.shared.alg || "lru",
      frames: clampInt(params.frames ?? ctx.shared.frames, 1, 32, 3),
      refs: params.refs || ctx.shared.refs || TEXTBOOK,
    };
    let data = null, cur = 0, timer = null, cols = [];

    const refs = refsInput({ value: st.refs, onChange: (v) => { st.refs = v; run(); } });
    const frames = stepper({ label: "Frames", value: st.frames, min: 1, max: 32, onChange: (v) => { st.frames = v; run(); } });
    const algSel = selectEl(ctx.algs.map((a) => ({ value: a.key, label: a.name })), st.alg, (v) => { st.alg = v; run(); });
    const algField = field({ label: "Algorithm", control: algSel });
    const status = statusLine();

    const out = h("div", { class: "stack-lg" });
    root.append(
      viewHead(this.title, "Each column is one memory reference. Watch which page is loaded, which one is evicted, and the data structure that made the choice."),
      h("section", { class: "sheet", "aria-label": "Inputs" }, h("div", { class: "controls" }, refs.el, frames.el, algField.el)),
      status.el,
      out);

    const stop = () => {
      clearInterval(timer);
      timer = null;
      if (playBtn) playBtn.textContent = "Play";
    };
    let playBtn, range, speed, narration, dsBox, ledgerWrap;

    async function run() {
      stop();
      ctx.share({ refs: st.refs, frames: st.frames, alg: st.alg });
      ctx.setParams(st);
      refs.setError("");
      status.set("Running…");
      try {
        data = await api("simulate", { alg: st.alg, frames: st.frames, refs: st.refs }, "simulate");
      } catch (e) {
        if (isAbort(e)) return;
        status.set(e.message, true);
        if (/refer|refs|page/i.test(e.message)) refs.setError(e.message);
        return;
      }
      status.set(`${data.algorithm.name} with ${data.frames} frame${data.frames > 1 ? "s" : ""}: ${data.summary.faults} page faults in ${data.n} references.`);
      render();
    }

    function render() {
      const a = data.algorithm;
      const sum = data.summary;
      out.replaceChildren();

      const stats = h("dl", { class: "stats" },
        stat("Page faults", sum.faults, "is-fault"),
        stat("Hits", sum.hits, "is-hit"),
        stat("Hit ratio", fmt.pct(sum.hit_ratio)),
        stat("Write-backs", sum.writebacks),
        stat("References", data.n));

      playBtn = h("button", { type: "button", class: "btn primary", onclick: togglePlay }, "Play");
      range = h("input", { type: "range", min: 0, max: data.n - 1, value: data.n - 1, "aria-label": "Reference number", oninput: () => go(Number(range.value)) });
      speed = selectEl([
        { value: "900", label: "Slow" }, { value: "450", label: "Normal" }, { value: "150", label: "Fast" },
      ], "450", () => { if (timer) { stop(); togglePlay(); } });
      speed.setAttribute("aria-label", "Playback speed");
      const player = h("div", { class: "player" },
        h("button", { type: "button", class: "btn", onclick: () => go(cur - 1), "aria-label": "Previous reference" }, "◀ Back"),
        playBtn,
        h("button", { type: "button", class: "btn", onclick: () => go(cur + 1), "aria-label": "Next reference" }, "Next ▶"),
        range, speed);

      ledgerWrap = h("div", { class: "ledger-wrap", tabindex: "0", "aria-label": "Frame table, scrollable" }, buildLedger());
      narration = h("p", { class: "narration", "aria-live": "polite" });
      dsBox = h("div", { class: "ds-view" });

      out.append(
        h("section", { class: "sheet stack-lg", "aria-label": "Results" },
          h("div", {}, h("h2", { text: `${a.name}, ${data.frames} frame${data.frames > 1 ? "s" : ""}` }), stats),
          h("div", {},
            player,
            data.n > LEDGER_MAX
              ? h("p", { class: "banner note" }, h("p", { text: `The table shows the first ${LEDGER_MAX} references; the totals above cover all ${data.n}.` }))
              : null,
            ledgerWrap,
            h("div", { class: "legend" },
              h("span", {}, h("i", { class: "swatch loaded" }), "page fault: page loaded here"),
              h("span", {}, h("i", { class: "swatch used" }), "hit"),
              h("span", {}, h("i", { class: "swatch dirty" }), "dirty (modified) page"),
              h("span", {}, "struck-through: evicted page")),
            narration)),
        h("div", { class: "split" },
          h("section", { class: "sheet", "aria-label": "Data structure" }, h("h2", { text: `Inside the ${a.ds.toLowerCase()}` }), dsBox),
          h("section", { class: "sheet", "aria-label": "About the algorithm" },
            h("h2", { text: "How it decides" }),
            h("p", { text: a.summary }),
            h("dl", { class: "facts" },
              h("dt", { text: "Data structure" }), h("dd", { text: a.ds }),
              h("dt", { text: "Syllabus" }), h("dd", { text: a.unit }),
              h("dt", { text: "Cost per reference" }), h("dd", { class: "mono", text: a.complexity }),
              h("dt", { text: "Belady-safe" }), h("dd", { text: ["opt", "lru", "lru_stack"].includes(a.key) ? "Yes: a stack algorithm, more frames never hurt" : "Not guaranteed" })))));
      go(data.n - 1);
    }

    function buildLedger() {
      const n = Math.min(data.n, LEDGER_MAX);
      const steps = data.steps;
      cols = Array.from({ length: n }, () => []);
      const head = h("tr", {}, h("th", { scope: "row", text: "Reference" }));
      for (let i = 0; i < n; i++) {
        const th = h("th", { scope: "col" }, h("span", { class: "t", text: i + 1 }), String(steps[i].page), steps[i].w ? h("span", { class: "w", text: "w" }) : null);
        cols[i].push(th);
        head.append(th);
      }
      const body = h("tbody");
      for (let f = 0; f < data.frames; f++) {
        const tr = h("tr", { class: "frame" }, h("th", { scope: "row", text: `Frame ${f}` }));
        for (let i = 0; i < n; i++) {
          const stp = steps[i];
          const p = stp.frames[f];
          const cls = [
            stp.slot === f ? (stp.hit ? "used" : "loaded") : "",
            p >= 0 && stp.dirty[f] ? "dirty" : "",
          ].join(" ").trim();
          const td = h("td", { class: cls || null, text: p >= 0 ? p : "" });
          cols[i].push(td);
          tr.append(td);
        }
        body.append(tr);
      }
      const res = h("tr", { class: "result" }, h("th", { scope: "row", text: "Fault/Hit" }));
      const vic = h("tr", { class: "victims" }, h("th", { scope: "row", text: "Evicted" }));
      for (let i = 0; i < n; i++) {
        const stp = steps[i];
        const r = h("td", { class: stp.hit ? "H" : "F", text: stp.hit ? "H" : "F", "aria-label": stp.hit ? "hit" : "page fault", title: stp.hit ? "hit" : "page fault" });
        const v = h("td", { class: stp.wb ? "wb" : null, text: stp.victim >= 0 ? stp.victim : "", title: stp.wb ? "Dirty: written back to disk" : null });
        cols[i].push(r, v);
        res.append(r);
        vic.append(v);
      }
      body.append(res, vic);
      return h("table", { class: "ledger" }, h("thead", {}, head), body);
    }

    function go(i, scroll = true) {
      if (!data) return;
      cur = Math.max(0, Math.min(data.n - 1, i));
      range.value = cur;
      const shown = Math.min(cur, cols.length - 1);
      cols.forEach((cells, c) => {
        const fut = c > shown;
        const now = c === shown;
        for (const cell of cells) {
          cell.classList.toggle("future", fut);
          cell.classList.toggle("current", now);
        }
      });
      if (scroll && cols[shown]) {
        const th = cols[shown][0];
        ledgerWrap.scrollLeft = th.offsetLeft - ledgerWrap.clientWidth / 2;
      }
      const stp = data.steps[cur];
      narration.replaceChildren(...narrate(stp, cur, data.n));
      dsBox.replaceChildren(renderDS(data.algorithm.key, stp.state));
      if (cur === data.n - 1) stop();
    }

    function togglePlay() {
      if (timer) return stop();
      if (cur >= data.n - 1) go(0);
      playBtn.textContent = "Pause";
      timer = setInterval(() => go(cur + 1), Number(speed.value));
    }

    run();
    return () => stop();
  },
};

function stat(label, value, cls) {
  return h("div", { class: cls || null }, h("dt", { text: label }), h("dd", { text: value }));
}

function narrate(stp, i, n) {
  const pre = `Reference ${i + 1} of ${n}: page ${stp.page}${stp.w ? " (write)" : ""} `;
  if (stp.hit) {
    return [pre, "is already in frame ", String(stp.slot), ": ", h("strong", { class: "H", text: "hit" }), "."];
  }
  const parts = [pre, "is not in memory: ", h("strong", { class: "F", text: "page fault" }), `. Loaded into frame ${stp.slot}`];
  if (stp.victim >= 0) {
    parts.push(`, evicting page ${stp.victim}`);
    if (stp.wb) parts.push(" (it was dirty, so it was written back to disk first)");
  } else {
    parts.push(", which was free");
  }
  parts.push(".");
  return parts;
}

function clampInt(v, lo, hi, def) {
  const n = Number.parseInt(v, 10);
  return Number.isFinite(n) ? Math.min(hi, Math.max(lo, n)) : def;
}
