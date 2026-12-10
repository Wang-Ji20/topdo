// One sync of todo.txt with the Worker, the steps of docs/design/sync.md, "A sync, step by step".
// The merge is core's merge3, through the bridge; this file only moves the texts.
import type { Store } from "./storage";

export type SyncResult = "synced" | "offline" | "wrong token" | "failed";

export interface SyncDeps {
  store: Store;
  merge(base: string, local: string, remote: string): string;
  fetch: typeof fetch;
  server: string; // the Worker's address, without a final "/"
  // The app's bearer token. The page has none: it signed in once (signIn), and the browser sends
  // the gate's cookie with every request to its own address.
  token?: string;
}

// How often a sync starts again when another device wrote in between (412), before it gives up.
const Attempts = 3;

interface Remote {
  text: string;
  version: string | null; // null: the server has no todo.txt yet
}

class SyncError extends Error {
  constructor(readonly result: SyncResult) {
    super(result);
  }
}

function failure(status: number): SyncError {
  return new SyncError(status === 401 ? "wrong token" : "failed");
}

async function request(deps: SyncDeps, init: RequestInit): Promise<Response> {
  const auth: Record<string, string> = deps.token ? { Authorization: `Bearer ${deps.token}` } : {};
  const headers = { ...init.headers, ...auth };
  try {
    return await deps.fetch(`${deps.server}/todo.txt`, { ...init, headers, cache: "no-store" });
  } catch {
    throw new SyncError("offline");
  }
}

// Step 1: the server's file and its version.
async function fetchRemote(deps: SyncDeps): Promise<Remote> {
  const response = await request(deps, { method: "GET" });
  if (response.status === 404) {
    return { text: "", version: null };
  }
  if (!response.ok) {
    throw failure(response.status);
  }
  return { text: await response.text(), version: response.headers.get("ETag") };
}

// Step 4: the merge, written over the version of step 1. Its new version, or null on 412.
async function push(deps: SyncDeps, text: string, over: string | null): Promise<string | null> {
  const condition: Record<string, string> = over === null ? { "If-None-Match": "*" } : { "If-Match": over };
  const response = await request(deps, { method: "PUT", body: text, headers: condition });
  if (response.status === 412) {
    return null;
  }
  if (!response.ok) {
    throw failure(response.status);
  }
  return response.headers.get("ETag");
}

// One pass of steps 1 to 5. False if it must start again: the server or the file changed under it.
async function syncPass(deps: SyncDeps): Promise<boolean> {
  const remote = await fetchRemote(deps);
  const local = (await deps.store.get("file")) ?? "";
  const base = (await deps.store.get("base")) ?? "";
  const merged = deps.merge(base, local, remote.text);
  // Step 3. An edit saved since we read the file would be lost by writing the merge: start again.
  if (merged !== local) {
    if (((await deps.store.get("file")) ?? "") !== local) {
      return false;
    }
    await deps.store.set("file", merged);
  }
  await deps.store.set("base", remote.text);
  await deps.store.set("version", remote.version);
  if (merged === remote.text && remote.version !== null) {
    return true;
  }
  const version = await push(deps, merged, remote.version);
  if (version === null) {
    return false;
  }
  // Step 5.
  await deps.store.set("base", merged);
  await deps.store.set("version", version);
  return true;
}

export type SignInResult = "signed in" | "wrong token" | "offline" | "failed";

// Signs in at the Worker's gate: a right token sets an HttpOnly cookie, kept 30 days, that the
// page's own requests then carry. The page keeps no token (docs/design/web.md, "Setup").
export async function signIn(fetcher: typeof fetch, server: string, token: string): Promise<SignInResult> {
  try {
    const response = await fetcher(`${server}/_auth/login`, {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ token }),
    });
    if (response.ok) return "signed in";
    return response.status === 401 ? "wrong token" : "failed";
  } catch {
    return "offline";
  }
}

export async function syncTodos(deps: SyncDeps): Promise<SyncResult> {
  try {
    for (let attempt = 0; attempt < Attempts; ++attempt) {
      if (await syncPass(deps)) {
        return "synced";
      }
    }
    return "failed";
  } catch (error) {
    if (error instanceof SyncError) {
      return error.result;
    }
    throw error;
  }
}
