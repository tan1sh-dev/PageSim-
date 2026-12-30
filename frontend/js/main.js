// Router, navigation, theme, and the state shared between views.
import { api } from "./api.js";
import { h } from "./ui.js";
import belady from "./views/belady.js";
import speed from "./views/benchmark.js";
import compare from "./views/compare.js";
import simulate from "./views/simulate.js";
import thrashing from "./views/thrashing.js";
import vm from "./views/vm.js";
import workingset from "./views/workingset.js";

const views = [simulate, compare, belady, vm, workingset, thrashing, speed];
const main = document.getElementById("main");
const nav = document.getElementById("nav");

const ctx = {
  algs: [],
  pageTables: [],
  shared: {},
  share(obj) {
    Object.assign(this.shared, obj);
  },
  setParams(obj) {
    const qs = new URLSearchParams(Object.entries(obj).map(([k, v]) => [k, String(v)])).toString();
    history.replaceState(null, "", `#/${current.id}${qs ? `?${qs}` : ""}`);
  },
};

let current = simulate;
let cleanup = null;

function parseHash() {
  const m = location.hash.match(/^#\/([\w-]+)(?:\?(.*))?$/);
  const view = views.find((v) => v.id === m?.[1]) || simulate;
  return { view, params: Object.fromEntries(new URLSearchParams(m?.[2] || "")) };
}

function render() {
  const { view, params } = parseHash();
  cleanup?.();
  cleanup = null;
  current = view;
  main.replaceChildren();
  document.title = `${view.title} - PageSim`;
  for (const a of nav.querySelectorAll("a")) {
    if (a.dataset.id === view.id) a.setAttribute("aria-current", "page");
    else a.removeAttribute("aria-current");
  }
  cleanup = view.mount(main, params, ctx) || null;
}

function buildNav() {
  nav.replaceChildren(...views.map((v) => h("li", {}, h("a", { href: `#/${v.id}`, "data-id": v.id, text: v.label }))));
}

function setupTheme() {
  const btn = document.getElementById("theme");
  const root = document.documentElement;
  const isDark = () => root.dataset.theme
    ? root.dataset.theme === "dark"
    : matchMedia("(prefers-color-scheme: dark)").matches;
  const paint = () => {
    const dark = isDark();
    btn.textContent = dark ? "☀" : "☾";
    btn.setAttribute("aria-label", dark ? "Switch to light theme" : "Switch to dark theme");
  };
  btn.addEventListener("click", () => {
    root.dataset.theme = isDark() ? "light" : "dark";
    try { localStorage.setItem("pagesim-theme", root.dataset.theme); } catch { /* private mode */ }
    paint();
  });
  matchMedia("(prefers-color-scheme: dark)").addEventListener("change", paint);
  paint();
}

async function boot() {
  buildNav();
  setupTheme();
  try {
    const cat = await api("algorithms");
    ctx.algs = cat.algorithms;
    ctx.pageTables = cat.page_tables;
  } catch (e) {
    main.replaceChildren(h("div", { class: "banner" },
      h("p", {}, h("strong", { text: "The simulator backend is not running. " }), e.message),
      h("p", { text: "In the project folder run: pagesim serve   (or mingw32-make serve), then reload this page." })));
    return;
  }
  render();
  window.addEventListener("hashchange", () => {
    render();
    main.focus({ preventScroll: false });
  });
}

boot();
