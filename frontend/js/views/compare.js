// Every algorithm on the same reference string.
import { api, isAbort } from "../api.js";
import { algColor } from "../charts.js";
import { TEXTBOOK, refsInput } from "../refs.js";
import { fmt, h, statusLine, stepper, viewHead } from "../ui.js";

export default {
  id: "compare",
  label: "Compare",
  title: "Compare all algorithms",

  mount(root, params, ctx) {
    const st = {
      refs: params.refs || ctx.shared.refs || TEXTBOOK,
      frames: Math.min(128, Math.max(1, Number.parseInt(params.frames ?? ctx.shared.frames, 10) || 3)),
    };
    const refs = refsInput({ value: st.refs, onChange: (v) => { st.refs = v; run(); } });
    const frames = stepper({ label: "Frames", value: st.frames, min: 1, max: 128, onChange: (v) => { st.frames = v; run(); } });
    const status = statusLine();
    const out = h("div", { class: "stack-lg" });
    root.append(
      viewHead(this.title, "The same references and the same number of frames, run through all nine algorithms. OPT is the floor no real algorithm can beat, because it needs to know the future."),
      h("section", { class: "sheet", "aria-label": "Inputs" }, h("div", { class: "controls" }, refs.el, frames.el)),
      status.el,
      out);

    async function run() {
      ctx.share({ refs: st.refs, frames: st.frames });
      ctx.setParams(st);
      refs.setError("");
      status.set("Running…");
      let d;
      try {
        d = await api("compare", st, "compare");
      } catch (e) {
        if (isAbort(e)) return;
        status.set(e.message, true);
        refs.setError(e.message);
        return;
      }
      const best = d.results.filter((r) => r.best).map((r) => r.algorithm.name);
      status.set(`${d.n} references, ${d.frames} frames. Fewest faults without knowing the future: ${best.join(", ")} (${d.best_faults}). OPT: ${d.opt_faults}.`);
      const max = Math.max(...d.results.map((r) => r.faults), 1);
      const optPct = (d.opt_faults / max) * 100;

      out.replaceChildren(
        h("section", { class: "sheet", "aria-label": "Page faults chart" },
          h("h2", { text: "Page faults (fewer is better)" }),
          h("div", { class: "bars" },
            d.results.map((r) => [
              h("span", { class: "name", text: r.algorithm.name }),
              h("div", { class: "track" },
                h("div", {
                  class: "bar",
                  style: `width:${(r.faults / max) * 100}%;background:${algColor(r.algorithm.key)}`,
                  role: "img",
                  "aria-label": `${r.algorithm.name}: ${r.faults} faults`,
                }, String(r.faults)),
                h("span", { class: "opt-line", style: `left:${optPct}%`, "aria-hidden": "true", title: "OPT" })),
            ])),
          h("p", { class: "ds-caption", style: "margin-top:12px", text: "Dashed line: OPT, the lowest possible number of faults." })),
        h("section", { class: "sheet", "aria-label": "Results table" },
          h("h2", { text: "Details" }),
          h("div", { class: "table-wrap" },
            h("table", { class: "data" },
              h("thead", {}, h("tr", {},
                h("th", { text: "Algorithm" }), h("th", { text: "Data structure" }),
                h("th", { class: "n", text: "Faults" }), h("th", { class: "n", text: "Hits" }),
                h("th", { class: "n", text: "Hit ratio" }), h("th", { class: "n", text: "Write-backs" }),
                h("th", { class: "n", text: "Run time" }))),
              h("tbody", {}, d.results.map((r) => h("tr", { class: r.best ? "best" : null },
                h("td", {}, h("a", { href: `#/simulate?${new URLSearchParams({ alg: r.algorithm.key, frames: d.frames, refs: d.refs })}`, text: r.algorithm.name }),
                  r.best ? h("span", { class: "tag", text: "fewest" }) : null),
                h("td", { text: r.algorithm.ds }),
                h("td", { class: "n", text: r.faults }),
                h("td", { class: "n", text: r.hits }),
                h("td", { class: "n", text: fmt.pct(r.hit_ratio) }),
                h("td", { class: "n", text: r.writebacks }),
                h("td", { class: "n", text: `${fmt.num(r.runtime_us, 1)} µs` }))))))));
    }

    run();
  },
};
