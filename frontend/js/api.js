// Thin client for the C backend's JSON API.

export class ApiError extends Error {}

const OFFLINE =
  "Can't reach the PageSim server. Start it with: pagesim serve, then open http://127.0.0.1:8080";

let inflight = new Map();

/** GET /api/<path>?params. Aborts the previous request with the same key. */
export async function api(path, params = {}, key = path) {
  inflight.get(key)?.abort();
  const ctrl = new AbortController();
  inflight.set(key, ctrl);
  const qs = new URLSearchParams(
    Object.entries(params).filter(([, v]) => v !== undefined && v !== null && v !== ""),
  ).toString();
  let res;
  try {
    res = await fetch(`/api/${path}${qs ? `?${qs}` : ""}`, { signal: ctrl.signal });
  } catch (e) {
    if (e.name === "AbortError") throw e;
    throw new ApiError(OFFLINE);
  } finally {
    if (inflight.get(key) === ctrl) inflight.delete(key);
  }
  let body;
  try {
    body = await res.json();
  } catch {
    throw new ApiError(`The server answered ${res.status} without JSON.`);
  }
  if (!res.ok) throw new ApiError(body.error || `Request failed (${res.status}).`);
  return body;
}

export const isAbort = (e) => e?.name === "AbortError";
