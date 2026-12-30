// Reference-string input with presets and a generator, shared by several views.
import { api, isAbort } from "./api.js";
import { debounce, field, h, selectEl } from "./ui.js";

export const TEXTBOOK = "7,0,1,2,0,3,0,4,2,3,0,3,2,1,2,0,1,7,0,1";
export const BELADY = "1,2,3,4,1,2,5,1,2,3,4,5";
export const DIRTY = "1w,2,3,1,4w,5,2,1w,6,3,2,7,1,4";

export function refsInput({ value, onChange, presets = defaultPresets() }) {
  const input = h("input", {
    type: "text",
    class: "mono-input",
    value,
    spellcheck: "false",
    autocomplete: "off",
  });
  const f = field({
    label: "Reference string",
    hint: "Page numbers separated by commas. Add w for a write, for example 3w.",
    control: input,
    grow: true,
  });
  const fire = debounce(() => onChange(input.value.trim()), 350);
  input.addEventListener("input", fire);

  const set = (v) => {
    fire.cancel();
    input.value = v;
    f.setError("");
    onChange(v);
  };

  const gen = generator((v) => set(v));
  gen.el.hidden = true;
  const genBtn = h("button", {
    type: "button",
    class: "btn small",
    "aria-expanded": "false",
    onclick: () => {
      gen.el.hidden = !gen.el.hidden;
      genBtn.setAttribute("aria-expanded", String(!gen.el.hidden));
    },
  }, "Generate a string");

  f.el.append(
    h("div", { class: "presets" },
      presets.map((p) => h("button", { type: "button", class: "btn small", onclick: () => set(p.value), title: p.value }, p.label)),
      genBtn),
    gen.el);

  return { el: f.el, setError: f.setError, input, set };
}

export function defaultPresets() {
  return [
    { label: "Textbook example", value: TEXTBOOK },
    { label: "Belady's example", value: BELADY },
    { label: "With writes", value: DIRTY },
  ];
}

function generator(onDone) {
  const kind = selectEl([
    { value: "locality", label: "Locality (realistic)" },
    { value: "random", label: "Random" },
    { value: "loop", label: "Loop" },
  ], "locality", () => {});
  const num = (v, min, max) => h("input", { type: "number", value: v, min, max });
  const n = num(30, 1, 5000);
  const pages = num(10, 1, 1000);
  const write = num(0, 0, 100);
  const seed = num(42, 0, 99999);
  const err = h("p", { class: "status error", role: "alert" });
  const lab = (text, ctl) => {
    ctl.id = `gen-${text.replace(/\W+/g, "-").toLowerCase()}`;
    return h("div", { class: "field" }, h("label", { for: ctl.id, text }), ctl);
  };
  const el = h("div", { class: "gen-panel" },
    lab("Pattern", kind),
    lab("Length", n),
    lab("Distinct pages", pages),
    lab("Writes (%)", write),
    lab("Seed", seed),
    h("button", {
      type: "button",
      class: "btn primary",
      onclick: async () => {
        err.textContent = "";
        try {
          const r = await api("generate", {
            gen: kind.value, n: n.value, pages: pages.value, seed: seed.value,
            write: Number(write.value) / 100, ws: Math.max(2, Math.round(pages.value / 3)), phase: Math.max(4, Math.round(n.value / 4)),
          }, "gen");
          onDone(r.refs);
        } catch (e) {
          if (!isAbort(e)) err.textContent = e.message;
        }
      },
    }, "Generate"),
    err);
  return { el };
}
