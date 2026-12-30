// Small DOM helpers and form components shared by every view.

let uid = 0;
export const nextId = (p = "f") => `${p}-${++uid}`;

/** h("div", {class: "x", onclick: fn}, child, "text") */
export function h(tag, attrs = {}, ...kids) {
  const el = tag === "svg" || attrs?.svg
    ? document.createElementNS("http://www.w3.org/2000/svg", tag)
    : document.createElement(tag);
  for (const [k, v] of Object.entries(attrs || {})) {
    if (v == null || v === false || k === "svg") continue;
    if (k.startsWith("on") && typeof v === "function") el.addEventListener(k.slice(2), v);
    else if (k === "text") el.textContent = v;
    else if (k === "html") el.innerHTML = v;
    else if (k === "dataset") Object.assign(el.dataset, v);
    else if (k === "value" && "value" in el && !(el instanceof SVGElement)) el.value = v;
    else if (k === "checked") el.checked = !!v;
    else el.setAttribute(k, v === true ? "" : v);
  }
  for (const kid of kids.flat(Infinity)) {
    if (kid == null || kid === false) continue;
    el.append(kid instanceof Node ? kid : document.createTextNode(String(kid)));
  }
  return el;
}

export function s(tag, attrs = {}, ...kids) {
  return h(tag, { ...attrs, svg: true }, ...kids);
}

export function debounce(fn, ms = 300) {
  let t;
  const d = (...args) => {
    clearTimeout(t);
    t = setTimeout(() => fn(...args), ms);
  };
  d.cancel = () => clearTimeout(t);
  return d;
}

export const fmt = {
  pct: (x, d = 1) => `${(x * 100).toFixed(d)}%`,
  num: (x, d = 2) => (Number.isInteger(x) ? String(x) : x.toFixed(d)),
  int: (x) => Math.round(x).toLocaleString("en-US"),
  ns: (x) => (x >= 1e6 ? `${(x / 1e6).toFixed(2)} ms` : x >= 1e3 ? `${(x / 1e3).toFixed(2)} µs` : `${x.toFixed(1)} ns`),
  bytes: (b) => (b >= 1 << 20 ? `${(b / (1 << 20)).toFixed(1)} MiB` : b >= 1024 ? `${(b / 1024).toFixed(1)} KiB` : `${b} B`),
  hex: (x, width = 4) => `0x${x.toString(16).toUpperCase().padStart(width, "0")}`,
};

/** A labelled field with hint + error slot wired to aria-describedby. */
export function field({ label, hint, control, grow = false, id }) {
  const fid = id || control.id || nextId();
  control.id = fid;
  const hintId = hint ? `${fid}-hint` : null;
  const errId = `${fid}-err`;
  control.setAttribute("aria-describedby", [hintId, errId].filter(Boolean).join(" "));
  const err = h("div", { class: "error", id: errId, role: "alert" });
  const el = h("div", { class: `field${grow ? " grow" : ""}` },
    h("label", { for: fid, text: label }),
    control,
    hint && h("div", { class: "hint", id: hintId, text: hint }),
    err);
  return {
    el,
    control,
    setError(msg) {
      err.textContent = msg || "";
      if (msg) control.setAttribute("aria-invalid", "true");
      else control.removeAttribute("aria-invalid");
    },
  };
}

export function selectEl(options, value, onChange) {
  const el = h("select", { onchange: () => onChange(el.value) },
    options.map((o) => h("option", { value: o.value, text: o.label })));
  el.value = String(value);
  return el;
}

export function stepper({ label, value, min, max, onChange, hint }) {
  const input = h("input", { type: "number", min, max, step: 1, value, inputmode: "numeric" });
  const clamp = (v) => Math.min(max, Math.max(min, v));
  const commit = (v) => {
    input.value = clamp(v);
    onChange(Number(input.value));
  };
  input.addEventListener("change", () => {
    const v = Number.parseInt(input.value, 10);
    commit(Number.isFinite(v) ? v : min);
  });
  const f = field({ label, hint, control: input });
  const wrap = h("div", { class: "stepper" });
  f.el.insertBefore(wrap, input);
  wrap.append(
    h("button", { type: "button", "aria-label": `Decrease ${label.toLowerCase()}`, onclick: () => commit(Number(input.value) - 1), text: "−" }),
    input,
    h("button", { type: "button", "aria-label": `Increase ${label.toLowerCase()}`, onclick: () => commit(Number(input.value) + 1), text: "+" }));
  return f;
}

export function segmented({ label, name, options, value, onChange }) {
  const group = h("div", { class: "segmented", role: "radiogroup", "aria-label": label },
    options.map((o) => h("label", {},
      h("input", { type: "radio", name, value: o.value, checked: o.value === value, onchange: () => onChange(o.value) }),
      o.label)));
  return h("div", { class: "field" }, h("span", { class: "label", "aria-hidden": "true", text: label }), group);
}

/** Status line that stays mounted, so screen readers hear updates. */
export function statusLine() {
  const el = h("p", { class: "status", role: "status", "aria-live": "polite" });
  return {
    el,
    set(text, isError = false) {
      el.textContent = text;
      el.classList.toggle("error", isError);
    },
  };
}

export function viewHead(title, intro) {
  return h("div", { class: "view-head" }, h("h1", { text: title }), intro && h("p", { text: intro }));
}
