// topdo's sync server: todo.txt, ddl.txt, time.txt, projects.txt, the journal's days and the
// phone's usage in an R2 bucket, behind a secret token, each written only over the version the
// writer last saw. The merge happens on the devices. See docs/design/sync.md,
// docs/design/deadlines.md, docs/design/timer.md, docs/design/project-page.md and
// docs/design/wrapup.md, "Sync".
//
// The protocol itself is research-kit's filestore, which was taken from this file; the token
// check is research-kit's gate, so the web page can sign in once and keep no token
// (docs/design/web.md).
import { fileRoutes, r2Store } from "research-kit/filestore";
import type { Rules } from "research-kit/filestore";

export interface Env {
  TOKEN: string;
  BUCKET: R2Bucket;
}

export const rules: Rules = {
  files: ["todo.txt", "ddl.txt", "time.txt", "projects.txt"],
  folders: {
    // A day's journal: journal/2026-11-28.md.
    "journal/": /^\d{4}-\d{2}-\d{2}\.md$/,
    // A day's phone usage: phone/2026-11-28.txt.
    "phone/": /^\d{4}-\d{2}-\d{2}\.txt$/,
  },
  // A todo list is a few kilobytes; anything near this is not one.
  maxBytes: 1024 * 1024,
};

// Compares the bearer token with the TOKEN secret in constant time.
function authorized(request: Request, env: Env): boolean {
  const header = request.headers.get("Authorization") ?? "";
  const encoder = new TextEncoder();
  const given = encoder.encode(header);
  const expected = encoder.encode(`Bearer ${env.TOKEN}`);
  if (!env.TOKEN || given.byteLength !== expected.byteLength) {
    return false;
  }
  return crypto.subtle.timingSafeEqual(given, expected);
}

export default {
  async fetch(request, env) {
    if (!authorized(request, env)) {
      return new Response("wrong or missing token\n", {
        status: 401,
        headers: { "Content-Type": "text/plain; charset=utf-8" },
      });
    }
    return fileRoutes(request, rules, r2Store(env.BUCKET));
  },
} satisfies ExportedHandler<Env>;
