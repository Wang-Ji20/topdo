// The sync server, run in Cloudflare's local Workers runtime with an in-memory R2 bucket.
import { env, SELF } from "cloudflare:test";
import { beforeEach, describe, expect, it } from "vitest";

const Url = "https://topdo.test/todo.txt";
const Auth = { Authorization: "Bearer test-token" };

function get(headers: Record<string, string> = Auth) {
  return SELF.fetch(Url, { headers });
}

function put(body: string, headers: Record<string, string>) {
  return SELF.fetch(Url, { method: "PUT", body, headers: { ...Auth, ...headers } });
}

describe("the sync server", () => {
  beforeEach(async () => {
    await env.BUCKET.delete("todo.txt");
    await env.BUCKET.delete("ddl.txt");
    await env.BUCKET.delete("time.txt");
    await env.BUCKET.delete("projects.txt");
    const journal = await env.BUCKET.list({ prefix: "journal/" });
    for (const file of journal.objects) {
      await env.BUCKET.delete(file.key);
    }
  });

  it("keeps the journal's days and lists them with their versions", async () => {
    const day = "https://topdo.test/journal/2026-11-28.md";
    const written = await SELF.fetch(day, {
      method: "PUT",
      body: "# 2026-11-28 Saturday\n",
      headers: { ...Auth, "If-None-Match": "*" },
    });
    expect(written.status).toBe(200);
    const list = await SELF.fetch("https://topdo.test/journal/", { headers: Auth });
    expect(list.status).toBe(200);
    expect(await list.text()).toBe(`2026-11-28.md ${written.headers.get("ETag")}\n`);
    const read = await SELF.fetch(day, { headers: Auth });
    expect(read.headers.get("ETag")).toBe(written.headers.get("ETag"));
  });

  it("refuses other names under journal/", async () => {
    for (const name of ["journal/notes.md", "journal/2026-11-28.txt", "journal/a/2026-11-28.md"]) {
      const answer = await SELF.fetch(`https://topdo.test/${name}`, { headers: Auth });
      expect(answer.status).toBe(404);
    }
    const unauthorised = await SELF.fetch("https://topdo.test/journal/");
    expect(unauthorised.status).toBe(401);
  });

  it("keeps projects.txt too", async () => {
    const projects = "https://topdo.test/projects.txt";
    const written = await SELF.fetch(projects, {
      method: "PUT",
      body: "+AidWalk Paper accepted\n",
      headers: { ...Auth, "If-None-Match": "*" },
    });
    expect(written.status).toBe(200);
    const read = await SELF.fetch(projects, { headers: Auth });
    expect(await read.text()).toBe("+AidWalk Paper accepted\n");
  });

  it("keeps time.txt too", async () => {
    const time = "https://topdo.test/time.txt";
    const written = await SELF.fetch(time, {
      method: "PUT",
      body: "2026-11-28 14:10- +AidWalk\n",
      headers: { ...Auth, "If-None-Match": "*" },
    });
    expect(written.status).toBe(200);
    const read = await SELF.fetch(time, { headers: Auth });
    expect(await read.text()).toBe("2026-11-28 14:10- +AidWalk\n");
  });

  it("keeps ddl.txt beside todo.txt, each with its own version", async () => {
    const ddl = "https://topdo.test/ddl.txt";
    const deadlines = await SELF.fetch(ddl, {
      method: "PUT",
      body: "2026-12-08 CVPR\n",
      headers: { ...Auth, "If-None-Match": "*" },
    });
    expect(deadlines.status).toBe(200);
    expect((await get()).status).toBe(404); // todo.txt is still to come
    const read = await SELF.fetch(ddl, { headers: Auth });
    expect(await read.text()).toBe("2026-12-08 CVPR\n");
    expect((await SELF.fetch("https://topdo.test/other.txt", { headers: Auth })).status).toBe(404);
  });

  it("refuses a missing or wrong token", async () => {
    expect((await get({})).status).toBe(401);
    expect((await get({ Authorization: "Bearer guess" })).status).toBe(401);
  });

  it("has nothing before the first write", async () => {
    expect((await get()).status).toBe(404);
  });

  it("creates the file once", async () => {
    const created = await put("Buy milk\n", { "If-None-Match": "*" });
    expect(created.status).toBe(200);
    const again = await put("Other\n", { "If-None-Match": "*" });
    expect(again.status).toBe(412);
    const read = await get();
    expect(await read.text()).toBe("Buy milk\n");
    expect(read.headers.get("ETag")).toBe(created.headers.get("ETag"));
  });

  // Before the put carried the condition itself, both won about once in 25 tries.
  it("lets only one of two devices create the file at once", async () => {
    for (let i = 0; i < 100; i++) {
      await env.BUCKET.delete("todo.txt");
      const answers = await Promise.all([
        put("From the desktop\n", { "If-None-Match": "*" }),
        put("From the phone\n", { "If-None-Match": "*" }),
      ]);
      const statuses = answers.map((answer) => answer.status).sort();
      expect(statuses).toEqual([200, 412]);
    }
  });

  it("writes over the version the writer read, and only that one", async () => {
    const created = await put("Buy milk\n", { "If-None-Match": "*" });
    const first = created.headers.get("ETag");
    const desktop = await put("x Buy milk\n", { "If-Match": first! });
    expect(desktop.status).toBe(200);
    const phone = await put("Buy milk +Shop\n", { "If-Match": first! });
    expect(phone.status).toBe(412);
    expect(await (await get()).text()).toBe("x Buy milk\n");
  });

  // Cloudflare weakens the ETag of a compressed answer to W/"...", and clients send it back so.
  it("accepts the version Cloudflare weakened", async () => {
    const created = await put("Buy milk\n", { "If-None-Match": "*" });
    const weak = `W/${created.headers.get("ETag")}`;
    expect((await put("x Buy milk\n", { "If-Match": weak })).status).toBe(200);
  });

  it("refuses a blind write", async () => {
    expect((await put("Buy milk\n", {})).status).toBe(428);
  });

  it("refuses a file far too large for a todo list", async () => {
    const huge = "x".repeat(2 * 1024 * 1024);
    expect((await put(huge, { "If-None-Match": "*" })).status).toBe(413);
  });

  it("serves only todo.txt, by GET and PUT", async () => {
    expect((await SELF.fetch("https://topdo.test/other", { headers: Auth })).status).toBe(404);
    expect((await SELF.fetch(Url, { method: "DELETE", headers: Auth })).status).toBe(405);
  });

  it("lets the web page sign in once and sync with the cookie", async () => {
    const login = (token: string) =>
      SELF.fetch("https://topdo.test/_auth/login", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ token }),
      });
    const wrong = await login("guess");
    expect(wrong.status).toBe(401);
    expect(wrong.headers.get("Set-Cookie")).toBeNull();
    const right = await login("test-token");
    expect(right.status).toBe(200);
    const cookie = (right.headers.get("Set-Cookie") ?? "").split(";")[0];
    expect(cookie).toMatch(/^auth_token=/);
    const created = await SELF.fetch(Url, { method: "PUT", body: "From the page\n", headers: { cookie, "If-None-Match": "*" } });
    expect(created.status).toBe(200);
    expect(await (await SELF.fetch(Url, { headers: { cookie } })).text()).toBe("From the page\n");
    expect((await SELF.fetch(Url, { headers: { cookie: "auth_token=guess" } })).status).toBe(401);
  });
});
