// CPU utilisation against degree of multiprogramming.
import { api, isAbort } from "../api.js";
import { lineChart } from "../charts.js";
import { field, fmt, h, segmented, selectEl, statusLine, stepper, viewHead } from "../ui.js";

export default {
  id: "thrashing",
  label: "Thrashing",
  title: "Thrashing",

  mount(root, params, ctx) {
    const st = {
      alg: params.alg && params.alg !== "opt" ? params.alg : "lru",
      frames: params.frames || "48",
      max_procs: params.max_procs || "14",
      ws: params.ws || "6",
      disk: params.disk || "20",
      scope: params.scope === "global" ? "global" : "local",
      alloc: params.alloc === "proportional" ? "proportional" : "equal",
    };
    const algSel = selectEl(ctx.algs.filter((a) => !a.needs_future).map((a) => ({ value: a.key, label: a.name })), st.alg, (v) => { st.alg = v; run(); });
    const num = (label, key, min, max, hint) =>
      stepper({ label, hint, value: Number(st[key]), min, max, onChange: (v) => { st[key] = String(v); run(); } }).el;
    const status = statusLine();
    const out = h("div", { class: "stack-lg" });
    root.append(
      viewHead(this.title, "More processes keep the CPU busy while others wait for the disk, up to a point. Once each process has fewer frames than its working set, nearly every reference faults, the paging disk is saturated and CPU utilisation collapses."),
      h("section", { class: "sheet", "aria-label": "Inputs" },
        h("div", { class: "controls" },
          field({ label: "Replacement", control: algSel }).el,
          num("Physical frames", "frames", 4, 512),
          num("Up to processes", "max_procs", 1, 32),
          num("Locality per process", "ws", 1, 64, "pages"),
          num("Disk time per fault", "disk", 1, 500, "CPU ticks"),
          segmented({ label: "Replacement scope", name: "scope", value: st.scope, options: [{ value: "local", label: "Local" }, { value: "global", label: "Global" }], onChange: (v) => { st.scope = v; run(); } }),
          segmented({ label: "Frame allocation", name: "alloc", value: st.alloc, options: [{ value: "equal", label: "Equal" }, { value: "proportional", label: "Proportional" }], onChange: (v) => { st.alloc = v; run(); } }))),
      status.el,
      out);

    async function run() {
      ctx.setParams(st);
      status.set("Simulating processes…");
      let d;
      try {
        d = await api("thrashing", st, "thrash");
      } catch (e) {
        if (isAbort(e)) return;
        status.set(e.message, true);
        return;
      }
      const xs = d.points.map((p) => p.procs);
      const over = d.points.find((p) => p.wss_demand > d.frames);
      const markers = [{ x: d.peak.procs, label: `best: ${d.peak.procs} processes`, color: "var(--accent)", bottom: true }];
      const chart = lineChart({
        xs,
        series: [
          { key: "cpu", name: "CPU utilisation", values: d.points.map((p) => p.utilization * 100), color: "var(--accent)", width: 4 },
          { key: "disk", name: "Paging disk busy", values: d.points.map((p) => p.disk_util * 100), color: "var(--fault)", dash: "6 5" },
        ],
        markers,
        band: over ? { from: over.procs - 0.5 < xs[0] ? xs[0] : over.procs - 0.5, to: xs[xs.length - 1] } : null,
        yMax: 100,
        yFmt: (v) => `${v}%`,
        xLabel: "Processes in memory (degree of multiprogramming)",
        yLabel: "Busy time (%)",
        title: "CPU utilisation against number of processes",
      });
      status.set(`Best throughput at ${d.peak.procs} processes (${fmt.pct(d.peak.utilization)} CPU).${over ? ` From ${over.procs} processes the working sets need more than ${d.frames} frames.` : ""}`);

      out.replaceChildren(
        h("section", { class: "sheet", "aria-label": "Chart" },
          h("h2", { text: "CPU utilisation" }),
          chart.el,
          h("div", { class: "legend" },
            h("span", {}, h("i", { class: "swatch", style: "background:var(--accent);height:4px" }), "CPU utilisation"),
            h("span", {}, h("i", { class: "swatch", style: "background:var(--fault);height:3px" }), "paging disk busy"),
            over ? h("span", {}, h("i", { class: "swatch", style: "background:var(--fault-soft)" }), "working sets exceed physical memory") : null)),
        h("section", { class: "sheet", "aria-label": "Table" },
          h("h2", { text: "Per degree of multiprogramming" }),
          h("div", { class: "table-wrap" },
            h("table", { class: "data" },
              h("thead", {}, h("tr", {},
                h("th", { class: "n", text: "Processes" }), h("th", { class: "n", text: "Frames each" }),
                h("th", { class: "n", text: "Working sets need" }), h("th", { class: "n", text: "Fault rate" }),
                h("th", { class: "n", text: "Disk busy" }), h("th", { class: "n", text: "CPU" }))),
              h("tbody", {}, d.points.map((p) => h("tr", { class: p.procs === d.peak.procs ? "best" : null },
                h("td", { class: "n", text: p.procs }),
                h("td", { class: "n", text: d.scope === "global" ? "shared" : p.min_alloc === p.max_alloc ? p.min_alloc : `${p.min_alloc}–${p.max_alloc}` }),
                h("td", { class: "n", style: p.wss_demand > d.frames ? "color:var(--fault);font-weight:700" : null, text: `${fmt.num(p.wss_demand, 1)} / ${d.frames}` }),
                h("td", { class: "n", text: fmt.pct(p.fault_rate, 2) }),
                h("td", { class: "n", text: fmt.pct(p.disk_util) }),
                h("td", { class: "n", text: fmt.pct(p.utilization) }))))))),
        h("section", { class: "sheet", "aria-label": "Model" },
          h("h2", { text: "How the model works" }),
          h("p", { text: "Each process runs a reference string with locality. The CPU runs processes round robin from a circular ready queue, one reference per tick. A page fault blocks the process and puts it in the disk's FIFO queue; the disk serves one request at a time. Utilisation is CPU-busy ticks divided by total ticks." })));
    }

    run();
  },
};
