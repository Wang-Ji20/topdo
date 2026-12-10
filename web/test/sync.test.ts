// The page's sync (src/sync.ts) against a server in memory that answers as the Worker does
// (worker/src/index.ts): GET with an ETag, PUT only over the version it was given, and the gate's
// sign-in, whose cookie stands in for the token.
import { beforeAll, describe, expect, test } from "vitest";
import { memoryStore, type Store } from "../src/storage";
import { signIn, syncTodos } from "../src/sync";
import { loadCore, type Core } from "../src/topdo";

class FakeWorker {
  text: string | null = null;
  version = 0;
  // Runs before the next PUT is answered, as another device writing in between would.
  beforePut: (() => void) | null = null;
  // Whether this browser holds the gate's cookie: set by a right sign-in.
  cookie = false;

  readonly fetch = async (url: RequestInfo | URL, init: RequestInit = {}): Promise<Response> => {
    const headers = new Headers(init.headers);
    if (String(url).endsWith("/_auth/login")) {
      this.cookie = JSON.parse(String(init.body)).token === "secret";
      return new Response("", { status: this.cookie ? 200 : 401 });
    }
    const bearer = headers.get("Authorization");
    if (bearer === null ? !this.cookie : bearer !== "Bearer secret") return new Response("", { status: 401 });
    if (init.method === "GET") {
      if (this.text === null) return new Response("", { status: 404 });
      return new Response(this.text, { headers: { ETag: `"${this.version}"` } });
    }
    this.beforePut?.();
    this.beforePut = null;
    const ifMatch = headers.get("If-Match");
    const fits = ifMatch === null ? this.text === null : ifMatch === `"${this.version}"`;
    if (!fits) return new Response("", { status: 412 });
    this.write(String(init.body));
    return new Response("saved", { headers: { ETag: `"${this.version}"` } });
  };

  write(text: string) {
    this.text = text;
    this.version += 1;
  }
}

describe("syncTodos", () => {
  let core: Core;
  beforeAll(async () => {
    core = await loadCore();
  });

  const sync = (server: FakeWorker, store: Store, token = "secret") =>
    syncTodos({ store, merge: core.merge, fetch: server.fetch, server: "https://topdo.test", token });

  test("uploads the list when the server has none", async () => {
    const server = new FakeWorker();
    const store = memoryStore({ file: "Buy milk\n" });
    expect(await sync(server, store)).toBe("synced");
    expect(server.text).toBe("Buy milk\n");
    expect(await store.get("base")).toBe("Buy milk\n");
    expect(await store.get("version")).toBe('"1"');
  });

  test("a new browser takes the server's list", async () => {
    const server = new FakeWorker();
    server.write("Call the bank\n");
    const store = memoryStore();
    expect(await sync(server, store)).toBe("synced");
    expect(await store.get("file")).toBe("Call the bank\n");
    expect(server.version).toBe(1); // nothing to send back
  });

  test("merges edits made on both sides since the last sync", async () => {
    const server = new FakeWorker();
    server.write("a\nb\n");
    const store = memoryStore({ file: "a\nb\n", base: "a\nb\n", version: '"1"' });
    await store.set("file", "x 2026-12-09 a\nb\n");
    server.write("a\nb\nc\n");
    expect(await sync(server, store)).toBe("synced");
    expect(await store.get("file")).toBe("x 2026-12-09 a\nb\nc\n");
    expect(server.text).toBe("x 2026-12-09 a\nb\nc\n");
    expect(await store.get("base")).toBe(server.text);
  });

  test("starts again when another device writes in between", async () => {
    const server = new FakeWorker();
    server.write("a\n");
    const store = memoryStore({ file: "a\nmine\n", base: "a\n", version: '"1"' });
    server.beforePut = () => server.write("a\ntheirs\n");
    expect(await sync(server, store)).toBe("synced");
    expect(server.text).toBe("a\nmine\ntheirs\n");
    expect(await store.get("file")).toBe(server.text);
  });

  test("keeps the list when the token is wrong", async () => {
    const server = new FakeWorker();
    server.write("theirs\n");
    const store = memoryStore({ file: "mine\n" });
    expect(await sync(server, store, "wrong")).toBe("wrong token");
    expect(await store.get("file")).toBe("mine\n");
  });

  test("says offline when the server can't be reached", async () => {
    const store = memoryStore({ file: "mine\n" });
    const fetch = async () => {
      throw new TypeError("Failed to fetch");
    };
    const result = await syncTodos({ store, merge: core.merge, fetch, server: "https://topdo.test", token: "secret" });
    expect(result).toBe("offline");
    expect(await store.get("file")).toBe("mine\n");
  });

  test("syncs with no token once the browser has signed in", async () => {
    const server = new FakeWorker();
    server.write("theirs\n");
    const store = memoryStore({ file: "" });
    const page = () => syncTodos({ store, merge: core.merge, fetch: server.fetch, server: "https://topdo.test" });
    expect(await page()).toBe("wrong token");
    expect(await signIn(server.fetch, "https://topdo.test", "wrong")).toBe("wrong token");
    expect(await signIn(server.fetch, "https://topdo.test", "secret")).toBe("signed in");
    expect(await page()).toBe("synced");
    expect(await store.get("file")).toBe("theirs\n");
  });

  test("says offline when signing in can't reach the server", async () => {
    const fetch = async () => {
      throw new TypeError("Failed to fetch");
    };
    expect(await signIn(fetch, "https://topdo.test", "secret")).toBe("offline");
  });
});
