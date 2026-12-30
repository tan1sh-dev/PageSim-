// Faults vs number of frames, to expose Belady's anomaly.
import { api, isAbort } from "../api.js";
import { algColor, lineChart, seriesToggles } from "../charts.js";
import { BELADY, refsInput } from "../refs.js";
import { h, statusLine, stepper, viewHead } from "../ui.js";

export default {
  id: "belady",
  label: "Belady's anomaly",
  title: "Belady's anomaly",

  mount(root, params, ctx) {
    const st = {
      refs: params.refs || BELADY,
      max_frames: Math.min(32, Math.max(1, Number.parseInt(params.max_frames, 10) || 7)),
    };
    const refs = refsInput({ value: st.refs, onChange: (v) => { st.refs = v; run(); } });
    const maxf = stepper({ label: "Up to frames", value: st.max_frames, min: 2, max: 32, onChange: (v) => { st.max_frames = v; run(); } });
    const status = statusLine();
    const out = h("div", { class: "stack-lg" });
    root.append(
      viewHead(this.title, "You would expect more frames to mean fewer page faults. For FIFO that is not always true. LRU and OPT are stack algorithms: the pages they keep with f frames are always kept with f + 1 too, so they can never get worse."),
      h("section", { class: "sheet", "aria-label": "Inputs" }, h("div", { class: "controls" }, refs.el, maxf.el)),
      status.el,
      out);

    async function run() {
      ctx.setParams(st);
      refs.setError("");
      status.set("Running…");
      let d;
      try {
        d = await api("belady", st, "belady");
      } catch (e) {
        if (isAbort(e)) return;
        status.set(e.message, true);
        refs.setError(e.message);
        return;
      }
      const xs = Array.from({ length: d.max_frames }, (_, i) => i + 1);
      const ordered = [...d.curves.filter((c) => c.algorithm.key !== "fifo"), d.curves.find((c) => c.algorithm.key === "fifo")]; // FIFO drawn last, on top
      const series = ordered.map((c) => ({
        key: c.algorithm.key,
        name: c.algorithm.name,
        values: c.faults,
        color: algColor(c.algorithm.key),
        dash: c.algorithm.key === "opt" ? "6 5" : null,
        width: c.algorithm.key === "fifo" ? 4 : null,
      }));
      const fifo = d.curves.find((c) => c.algorithm.key === "fifo");
      const markers = fifo.anomalies.map((a, i) => ({ x: a.to, label: `FIFO: ${a.faults_from} → ${a.faults_to}`, row: i }));
      const chart = lineChart({
        xs, series, markers,
        xLabel: "Frames", yLabel: "Page faults",
        title: "Page faults against number of frames",
      });
      const anomalous = d.curves.filter((c) => c.anomalies.length);
      status.set(anomalous.length
        ? `Anomaly found in: ${anomalous.map((c) => c.algorithm.name).join(", ")}.`
        : "No algorithm shows the anomaly on this string.");

      out.replaceChildren(
        anomalous.length
          ? h("div", { class: "banner" },
            anomalous.map((c) => h("p", {},
              h("strong", { text: `${c.algorithm.name}: ` }),
              c.anomalies.map((a) => `${a.from} frames give ${a.faults_from} faults, but ${a.to} frames give ${a.faults_to}.`).join(" "))))
          : h("div", { class: "banner note" }, h("p", { text: "No anomaly on this string. Try Belady's example: 1,2,3,4,1,2,5,1,2,3,4,5." })),
        h("section", { class: "sheet", "aria-label": "Chart" },
          h("h2", { text: "Page faults by number of frames" }),
          chart.el,
          seriesToggles(series, chart, (se) => ["fifo", "lru", "opt"].includes(se.key))),
        h("section", { class: "sheet", "aria-label": "Table" },
          h("div", { class: "table-wrap" },
            h("table", { class: "data" },
              h("thead", {}, h("tr", {}, h("th", { text: "Algorithm" }), xs.map((f) => h("th", { class: "n", text: `${f} fr` })))),
              h("tbody", {}, d.curves.map((c) => h("tr", {},
                h("td", { text: c.algorithm.name }),
                c.faults.map((v, i) => {
                  const up = i > 0 && v > c.faults[i - 1];
                  return h("td", { class: "n", style: up ? "color:var(--fault);font-weight:800" : null, text: up ? `${v} ↑` : v });
                }))))))));
    }

    run();
  },
};
