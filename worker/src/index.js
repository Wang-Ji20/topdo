// topdo's sync server: todo.txt, ddl.txt, time.txt, projects.txt and the journal's files in an R2
// bucket, behind a secret token, each written only over the version the writer last saw. The
// merge happens on the devices. See docs/design/sync.md, docs/design/deadlines.md,
// docs/design/timer.md, docs/design/project-page.md and docs/design/wrapup.md, "Sync".

// The files it keeps, each under its own name.
const Keys = ["todo.txt", "ddl.txt", "time.txt", "projects.txt"];
// A day's journal: journal/2026-11-28.md.
const JournalKey = /^journal\/\d{4}-\d{2}-\d{2}\.md$/;
// A day's phone usage: phone/2026-11-28.txt.
const PhoneKey = /^phone\/\d{4}-\d{2}-\d{2}\.txt$/;
// A todo list is a few kilobytes; anything near this is not one.
const MaxBytes = 1024 * 1024;

function answer(status, text, headers = {}) {
  return new Response(text + "\n", {
    status,
    headers: { "Content-Type": "text/plain; charset=utf-8", ...headers },
  });
}

// Compares the bearer token with the TOKEN secret in constant time.
function authorized(request, env) {
  const header = request.headers.get("Authorization") ?? "";
  const encoder = new TextEncoder();
  const given = encoder.encode(header);
  const expected = encoder.encode(`Bearer ${env.TOKEN}`);
  if (!env.TOKEN || given.byteLength !== expected.byteLength) {
    return false;
  }
  return crypto.subtle.timingSafeEqual(given, expected);
}

// abc from "abc" or W/"abc": Cloudflare weakens the ETag of a compressed answer, and the
// version is the same either way.
function bareEtag(etag) {
  return etag.replace(/^W\//, "").replaceAll('"', "");
}

async function read(env, key) {
  const file = await env.BUCKET.get(key);
  if (file === null) {
    return answer(404, `no ${key} yet`);
  }
  return new Response(file.body, {
    headers: { "Content-Type": "text/plain; charset=utf-8", ETag: file.httpEtag },
  });
}

// Writes only over the version in If-Match, or only a new file with If-None-Match: *. A write
// without either could overwrite another device's edit, so it is refused.
async function write(request, env, key) {
  const ifMatch = request.headers.get("If-Match");
  const ifNoneMatch = request.headers.get("If-None-Match");
  if (ifMatch === null && ifNoneMatch !== "*") {
    return answer(428, "send If-Match with the version you read, or If-None-Match: *");
  }
  const body = await request.arrayBuffer();
  if (body.byteLength > MaxBytes) {
    return answer(413, "too large for a todo list");
  }
  if (ifNoneMatch === "*" && (await env.BUCKET.head(key)) !== null) {
    return answer(412, `${key} exists`);
  }
  // The head() above answers most creates clearly; only the put's own condition is atomic, so
  // two devices creating the file at once can't both succeed.
  const onlyIf = ifMatch === null ? { etagDoesNotMatch: "*" } : { etagMatches: bareEtag(ifMatch) };
  const written = await env.BUCKET.put(key, body, { onlyIf });
  if (written === null) {
    return answer(412, `${key} has changed since that version`);
  }
  return answer(200, "saved", { ETag: written.httpEtag });
}

// The folder's files, one "2026-11-28.md <version>" line each, the version as a GET's ETag.
async function listFolder(env, prefix, pattern) {
  const lines = [];
  let cursor;
  do {
    const page = await env.BUCKET.list({ prefix, cursor });
    for (const file of page.objects) {
      if (pattern.test(file.key)) {
        lines.push(`${file.key.slice(prefix.length)} ${file.httpEtag}`);
      }
    }
    cursor = page.truncated ? page.cursor : undefined;
  } while (cursor);
  return new Response(lines.map((line) => line + "\n").join(""), {
    headers: { "Content-Type": "text/plain; charset=utf-8" },
  });
}

export default {
  async fetch(request, env) {
    if (!authorized(request, env)) {
      return answer(401, "wrong or missing token");
    }
    const url = new URL(request.url);
    const key = url.pathname.slice(1);
    if (key === "journal/") {
      return request.method === "GET"
        ? listFolder(env, "journal/", JournalKey)
        : answer(405, "GET", { Allow: "GET" });
    }
    if (key === "phone/") {
      return request.method === "GET"
        ? listFolder(env, "phone/", PhoneKey)
        : answer(405, "GET", { Allow: "GET" });
    }
    if (!Keys.includes(key) && !JournalKey.test(key) && !PhoneKey.test(key)) {
      return answer(404, `the files here are ${Keys.map((each) => `/${each}`).join(", ")}`);
    }
    if (request.method === "GET") {
      return read(env, key);
    }
    if (request.method === "PUT") {
      return write(request, env, key);
    }
    return answer(405, "GET or PUT", { Allow: "GET, PUT" });
  },
};
