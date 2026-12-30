// Measured cost per reference as memory grows: O(f) vs O(log f) vs O(1).
import { api, isAbort } from "../api.js";
import { algColor, lineChart, seriesToggles } from "../charts.js";
import { fmt, h, statusLine, viewHead } from "../ui.js";

export default {
  id: "speed",
  label: "Speed",
  title: "How fast is each data structure?",

  mount(root, params, ctx) {
    const status = statusLine();
    const out = h("div", { class: "stack-lg" });
    const btn = h("button", { type: "button", class: "btn primary", onclick: run }, "Run benchmark");
    root.append(
      viewHead(this.title, "The same algorithm can be cheap or expensive depending on its data structure. Both LRU versions evict the same pages, but the stack version searches the whole stack on every reference."),
      h("section", { class: "sheet" },
        h("p", { style: "margin-top:0", text: "Times 20,000 references per algorithm at 8 to 512 frames, inside the C backend. Takes a second or two." }),
        btn),
      status.el,
      out);

    async function run() {
      btn.disabled = true;
      status.set("Benchmarking in C…");
      let d;
      try {
        d = await api("benchmark", { n: 20000 }, "bench");
      } catch (e) {
        if (!isAbort(e)) status.set(e.message, true);
        btn.disabled = false;
        return;
      }
      btn.disabled = false;
      const xs = d.rows.map((r) => r.frames);
      const series = d.algorithms.map((a) => ({
        key: a.key,
        name: `${a.name}  ${a.complexity}`,
        values: d.rows.map((r) => Math.max(0.1, r.ns_per_ref[a.key])),
        color: algColor(a.key),
        width: a.key === "lru" || a.key === "lru_stack" ? 4 : null,
      }));
      const chart = lineChart({
        xs: xs.map((x) => Math.log2(x)),
        series,
        logY: true,
        xFmt: (v) => String(2 ** Math.round(v)),
        yFmt: (v) => (v >= 1000 ? `${v / 1000} µs` : `${v} ns`),
        xLabel: "Frames (log scale)",
        yLabel: "Time per reference (log scale)",
        title: "Time per reference against number of frames",
      });
      const last = d.rows[d.rows.length - 1].ns_per_ref;
      status.set(`At ${xs[xs.length - 1]} frames, LRU with a stack takes ${fmt.ns(last.lru_stack)} per reference; with a hash map and linked list, ${fmt.ns(last.lru)}.`);
      out.replaceChildren(
        h("section", { class: "sheet", "aria-label": "Chart" },
          h("h2", { text: "Time per reference" }),
          chart.el,
          seriesToggles(series, chart, (se) => ["lru", "lru_stack", "opt", "fifo", "aging"].includes(se.key))),
        h("section", { class: "sheet", "aria-label": "Table" },
          h("div", { class: "table-wrap" },
            h("table", { class: "data" },
              h("thead", {}, h("tr", {}, h("th", { text: "Algorithm" }), h("th", { text: "Cost" }), xs.map((x) => h("th", { class: "n", text: `${x} fr` })))),
              h("tbody", {}, d.algorithms.map((a) => h("tr", {},
                h("td", { text: a.name }),
                h("td", { class: "mono", text: a.complexity }),
                d.rows.map((r) => h("td", { class: "n", text: fmt.ns(r.ns_per_ref[a.key]) }))))))),
          h("p", { class: "ds-caption", style: "margin-top:10px", text: "Wall-clock numbers vary from run to run and machine to machine; the trend as frames grow is the point." })));
    }

    if (params.run) run();
  },
};
