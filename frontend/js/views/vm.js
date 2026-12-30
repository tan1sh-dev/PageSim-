// Logical -> physical address translation with a TLB and a choice of page table.
import { api, isAbort } from "../api.js";
import { field, fmt, h, selectEl, statusLine, stepper, viewHead } from "../ui.js";

const DEFAULT_ADDRS = "0x0123, 0x1F40, 0x0127, 0x3A10w, 0x1F44, 0x5000, 0x0130, 0x3A18, 0x6F00w, 0x1F48";

export default {
  id: "vm",
  label: "Address translation",
  title: "Address translation",

  mount(root, params, ctx) {
    const st = {
      refs: params.refs || DEFAULT_ADDRS,
      page_size: params.page_size || "256",
      va_bits: params.va_bits || "16",
      pt: params.pt || "multi",
      levels: params.levels || "2",
      buckets: params.buckets || "4",
      tlb: params.tlb ?? "2",
      frames: params.frames || "3",
      alg: params.alg || "lru",
      tlb_ns: params.tlb_ns || "10",
      mem_ns: params.mem_ns || "100",
      fault_ms: params.fault_ms || "8",
    };
    const run = () => go();

    const addr = h("input", { type: "text", class: "mono-input", value: st.refs, spellcheck: "false" });
    const addrF = field({ label: "Logical addresses", hint: "Decimal or 0x hex, comma separated. Add w for a write.", control: addr, grow: true });
    let t;
    addr.addEventListener("input", () => {
      clearTimeout(t);
      t = setTimeout(() => { st.refs = addr.value.trim(); run(); }, 350);
    });

    const sel = (label, key, options, after) => {
      const el = selectEl(options, st[key], (v) => { st[key] = v; after?.(); run(); });
      return field({ label, control: el });
    };
    const num = (label, key, min, max, hint) => {
      const el = h("input", { type: "number", value: st[key], min, max, step: "any" });
      el.addEventListener("change", () => { st[key] = el.value; run(); });
      return field({ label, control: el, hint });
    };
    const levelsF = sel("Levels", "levels", [{ value: "2", label: "2" }, { value: "3", label: "3" }]);
    const bucketsF = num("Buckets", "buckets", 1, 4096);
    const showPtOpts = () => {
      levelsF.el.hidden = st.pt !== "multi";
      bucketsF.el.hidden = st.pt !== "hashed";
    };

    const status = statusLine();
    const out = h("div", { class: "stack-lg" });
    root.append(
      viewHead(this.title, "The CPU issues logical addresses. The MMU splits each one into a page number and an offset, checks the TLB, walks the page table on a miss, and pages in from disk on a fault."),
      h("section", { class: "sheet stack-lg", "aria-label": "Inputs" },
        h("div", { class: "controls" }, addrF.el),
        h("div", { class: "controls" },
          sel("Page size", "page_size", [256, 1024, 4096, 16384, 65536].map((v) => ({ value: String(v), label: fmt.bytes(v) }))).el,
          sel("Address width", "va_bits", [12, 16, 20, 24, 32].map((v) => ({ value: String(v), label: `${v} bits` }))).el,
          sel("Page table", "pt", ctx.pageTables.map((p) => ({ value: p.key, label: `${p.name} (${p.ds})` })), showPtOpts).el,
          levelsF.el, bucketsF.el,
          stepper({ label: "TLB entries", value: Number(st.tlb), min: 0, max: 64, onChange: (v) => { st.tlb = String(v); run(); } }).el,
          stepper({ label: "Frames", value: Number(st.frames), min: 1, max: 32, onChange: (v) => { st.frames = String(v); run(); } }).el,
          sel("Replacement", "alg", ctx.algs.map((a) => ({ value: a.key, label: a.name }))).el),
        h("div", { class: "controls" },
          num("TLB lookup (ns)", "tlb_ns", 0, 1e6).el,
          num("Memory access (ns)", "mem_ns", 1, 1e6).el,
          num("Page fault service (ms)", "fault_ms", 0, 1000).el)),
      status.el,
      out);
    showPtOpts();

    async function go() {
      ctx.setParams(st);
      addrF.setError("");
      status.set("Translating…");
      let d;
      try {
        d = await api("simulate", { ...st, mode: "addr" }, "vm");
      } catch (e) {
        if (isAbort(e)) return;
        status.set(e.message, true);
        if (/address|refer/i.test(e.message)) addrF.setError(e.message);
        return;
      }
      const m = d.mmu;
      status.set(`${d.n} addresses translated: ${m.tlb_hits} TLB hits, ${d.summary.faults} page faults.`);
      const hexW = Math.ceil(m.va_bits / 4);
      const physBits = m.offset_bits + Math.max(1, Math.ceil(Math.log2(d.frames)));
      const physW = Math.max(hexW, Math.ceil(physBits / 4));

      // address layout diagram
      const segs = m.level_bits.map((b, i) => ({
        cls: `lvl${i}`,
        name: m.levels > 1 ? `p${i + 1}` : "page number",
        bits: b,
        note: m.levels > 1 ? `index into level-${i + 1} table` : `${m.vpages} pages`,
      }));
      segs.push({ cls: "off", name: "offset", bits: m.offset_bits, note: `byte within ${fmt.bytes(m.page_size)}` });
      const layout = h("div", { class: "addr-bits", role: "img", "aria-label": segs.map((x) => `${x.name} ${x.bits} bits`).join(", ") },
        segs.map((x) => h("div", { class: x.cls, style: `flex:${x.bits}` }, h("b", { text: x.name }), h("span", { text: `${x.bits} bits` }), h("span", { text: x.note }))));

      const h_ = m.tlb_hit_ratio;
      const L = m.avg_walk_refs;
      const tt = m.tlb_size ? m.tlb_ns : 0;
      const formula = m.tlb_size
        ? `EAT = h(t + m) + (1 − h)(t + L·m + m) = ${fmt.num(h_, 2)}(${tt} + ${m.mem_ns}) + ${fmt.num(1 - h_, 2)}(${tt} + ${fmt.num(L, 2)}·${m.mem_ns} + ${m.mem_ns}) = ${fmt.num(m.eat_formula_ns, 1)} ns`
        : `EAT = L·m + m = ${fmt.num(L, 2)}·${m.mem_ns} + ${m.mem_ns} = ${fmt.num(m.eat_formula_ns, 1)} ns (no TLB)`;

      out.replaceChildren(
        h("section", { class: "sheet stack-lg", "aria-label": "Address layout" },
          h("div", {},
            h("h2", { text: `How a ${m.va_bits}-bit address is split` }),
            layout)),
        h("section", { class: "sheet", "aria-label": "Translations" },
          h("h2", { text: "Each translation" }),
          h("div", { class: "table-wrap" },
            h("table", { class: "data" },
              h("thead", {}, h("tr", {},
                ["#", "Logical", "Page", "Offset", "TLB", "Table refs", "Result", "Frame", "Physical", "Time"].map((c, i) =>
                  h("th", { class: i >= 2 && i !== 4 && i !== 6 ? "n" : null, text: c })))),
              h("tbody", {}, d.steps.map((s, i) => h("tr", {},
                h("td", { class: "n", text: i + 1 }),
                h("td", { class: "mono", text: `${fmt.hex(s.addr, hexW)}${s.w ? " w" : ""}` }),
                h("td", { class: "n", text: s.page }),
                h("td", { class: "n", text: fmt.hex(s.offset, Math.ceil(m.offset_bits / 4)) }),
                h("td", {}, m.tlb_size ? h("span", { class: `pill ${s.tlb ? "H" : "F"}`, text: s.tlb ? "hit" : "miss" }) : "none"),
                h("td", { class: "n", text: s.tlb ? "0" : s.walk }),
                h("td", {}, h("span", { class: `pill ${s.hit ? "H" : "F"}`, text: s.hit ? "in memory" : "page fault" }),
                  s.victim >= 0 ? ` evicts ${s.victim}${s.wb ? " (dirty)" : ""}` : ""),
                h("td", { class: "n", text: s.slot }),
                h("td", { class: "n mono", text: fmt.hex(s.phys, physW) }),
                h("td", { class: "n", text: fmt.ns(s.ns) }))))))),
        h("div", { class: "split" },
          h("section", { class: "sheet", "aria-label": "Effective access time" },
            h("h2", { text: "Effective access time" }),
            h("dl", { class: "stats", style: "margin-bottom:16px" },
              h("div", { class: "is-hit" }, h("dt", { text: "TLB hit ratio (h)" }), h("dd", { text: m.tlb_size ? fmt.pct(h_) : "–" })),
              h("div", {}, h("dt", { text: "EAT without faults" }), h("dd", { text: fmt.ns(m.eat_memory_ns) })),
              h("div", { class: "is-fault" }, h("dt", { text: "EAT with faults" }), h("dd", { text: fmt.ns(m.eat_total_ns) }))),
            h("p", { class: "formula", text: formula }),
            h("p", { class: "ds-caption", text: `t = TLB time, m = memory time, L = ${fmt.num(L, 2)} memory references per page-table walk (measured). Page faults (rate ${fmt.pct(m.fault_rate)}) cost ${m.fault_ms} ms each, which is why even a small fault rate dominates the average.` })),
          h("section", { class: "sheet", "aria-label": "Page table comparison" },
            h("h2", { text: "Same addresses, every page table" }),
            h("div", { class: "table-wrap" },
              h("table", { class: "data" },
                h("thead", {}, h("tr", {}, h("th", { text: "Page table" }), h("th", { class: "n", text: "Size" }), h("th", { class: "n", text: "Refs per walk" }), h("th", { class: "n", text: "EAT" }))),
                h("tbody", {}, d.pt_compare.map((p) => h("tr", { class: p.key === m.page_table ? "best" : null },
                  h("td", {}, p.name, h("div", { class: "ds-caption", style: "margin:0", text: p.ds })),
                  h("td", { class: "n", text: fmt.bytes(p.bytes) }),
                  h("td", { class: "n", text: fmt.num(p.avg_walk_refs, 2) }),
                  h("td", { class: "n", text: fmt.ns(p.eat_memory_ns) })))))),
            h("p", { class: "ds-caption", style: "margin-top:10px", text: "A flat table needs an entry for every virtual page. The multi-level tree only allocates the tables that are used, at the cost of one memory reference per level." }))));
    }

    go();
  },
};
