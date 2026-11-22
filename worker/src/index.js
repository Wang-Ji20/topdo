// topdo's sync server: one todo.txt in an R2 bucket, behind a secret token, written only over the
// version the writer last saw. The merge happens on the devices. See docs/design/sync.md.

const Key = "todo.txt";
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

async function read(env) {
  const file = await env.BUCKET.get(Key);
  if (file === null) {
    return answer(404, "no todo.txt yet");
  }
  return new Response(file.body, {
    headers: { "Content-Type": "text/plain; charset=utf-8", ETag: file.httpEtag },
  });
}

// Writes only over the version in If-Match, or only a new file with If-None-Match: *. A write
// without either could overwrite another device's edit, so it is refused.
async function write(request, env) {
  const ifMatch = request.headers.get("If-Match");
  const ifNoneMatch = request.headers.get("If-None-Match");
  if (ifMatch === null && ifNoneMatch !== "*") {
    return answer(428, "send If-Match with the version you read, or If-None-Match: *");
  }
  const body = await request.arrayBuffer();
  if (body.byteLength > MaxBytes) {
    return answer(413, "too large for a todo list");
  }
  if (ifNoneMatch === "*" && (await env.BUCKET.head(Key)) !== null) {
    return answer(412, "todo.txt exists");
  }
  const onlyIf = ifMatch === null ? undefined : { etagMatches: bareEtag(ifMatch) };
  const written = await env.BUCKET.put(Key, body, { onlyIf });
  if (written === null) {
    return answer(412, "todo.txt has changed since that version");
  }
  return answer(200, "saved", { ETag: written.httpEtag });
}

export default {
  async fetch(request, env) {
    if (!authorized(request, env)) {
      return answer(401, "wrong or missing token");
    }
    const url = new URL(request.url);
    if (url.pathname !== `/${Key}`) {
      return answer(404, `the only file here is /${Key}`);
    }
    if (request.method === "GET") {
      return read(env);
    }
    if (request.method === "PUT") {
      return write(request, env);
    }
    return answer(405, "GET or PUT", { Allow: "GET, PUT" });
  },
};
