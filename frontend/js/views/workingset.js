// Denning's working-set model over a reference string.
import { api, isAbort } from "../api.js";
import { TEXTBOOK, refsInput } from "../refs.js";
import { fmt, h, statusLine, stepper, viewHead } from "../ui.js";

export default {
  id: "workingset",
  label: "Working set",
  title: "Working-set model",

  mount(root, params, ctx) {
    const st = {
      refs: params.refs || ctx.shared.refs || TEXTBOOK,
      delta: Math.min(1000, Math.max(1, Number.parseInt(params.delta, 10) || 4)),
    };
    let data = null, sel = 0;
    const refs = refsInput({ value: st.refs, onChange: (v) => { st.refs = v; run(); } });
    const delta = stepper({ label: "Window Δ", hint: "How many recent references count", value: st.delta, min: 1, max: 1000, onChange: (v) => { st.delta = v; run(); } });
    const status = statusLine();
    const out = h("div", { class: "stack-lg" });
    root.append(
      viewHead(this.title, "The working set is the set of pages used in the last Δ references. A process needs that many frames to run without constant faults. If the working sets of all processes add up to more than the frames available, the system thrashes."),
      h("section", { class: "sheet", "aria-label": "Inputs" }, h("div", { class: "controls" }, refs.el, delta.el)),
      status.el,
      out);

    async function run() {
      ctx.share({ refs: st.refs });
      ctx.setParams(st);
      refs.setError("");
      try {
        data = await api("workingset", st, "ws");
      } catch (e) {
        if (isAbort(e)) return;
        status.set(e.message, true);
        refs.setError(e.message);
        return;
      }
      status.set(`Average working set ${fmt.num(data.avg, 2)} pages, largest ${data.max}, with Δ = ${data.delta}.`);
      sel = data.n - 1;
      render();
    }

    function render() {
      const steps = data.refs.split(",");
      const maxH = Math.max(1, data.max);
      const detail = h("div", { "aria-live": "polite" });
      const showDetail = () => {
        const set = data.sets?.[sel];
        const from = Math.max(0, sel - data.delta + 1);
        detail.replaceChildren(
          h("p", { text: `After reference ${sel + 1} (page ${steps[sel]}), the window holds references ${from + 1}–${sel + 1}: ` },
            h("span", { class: "mono", text: steps.slice(from, sel + 1).join(", ") })),
          set ? h("div", { class: "chips" }, h("span", { class: "end", text: `WS = ` }), set.map((p) => h("span", { class: "chip", text: p })), h("span", { class: "end", text: `${set.length} pages` })) : null);
      };
      const bars = h("div", { style: `display:flex;align-items:flex-end;gap:3px;height:200px;overflow-x:auto;padding-bottom:4px` },
        data.sizes.map((v, i) => h("button", {
          type: "button",
          title: `Reference ${i + 1}: |WS| = ${v}`,
          "aria-label": `Reference ${i + 1}, page ${steps[i]}, working set size ${v}`,
          style: `flex:1 0 ${data.n > 80 ? 6 : 24}px;min-width:${data.n > 80 ? 6 : 24}px;height:${(v / maxH) * 100}%;border:0;border-radius:3px 3px 0 0;cursor:pointer;background:${i === sel ? "var(--fault)" : "var(--accent)"};color:var(--on-strong);font:inherit;font-size:11px;font-weight:800;padding:0`,
          onclick: () => { sel = i; render(); },
        }, data.n <= 80 ? String(v) : "")));
      out.replaceChildren(
        h("section", { class: "sheet stack-lg", "aria-label": "Working set over time" },
          h("div", {},
            h("h2", { text: "Working-set size after each reference" }),
            h("p", { class: "ds-caption", text: "Select a bar to see which pages are in the window. A sliding window (deque) holds the last Δ references and a hash map counts each page in it, so every step is O(1)." }),
            bars),
          detail));
      showDetail();
    }

    run();
  },
};
