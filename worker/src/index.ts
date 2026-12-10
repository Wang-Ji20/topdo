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
import { gate } from "research-kit/gate";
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

// The apps send "Authorization: Bearer <TOKEN>"; the web page signs in once at /_auth/login and
// then sends the gate's cookie. Without either, 401. The page's own files (web/dist) are served
// before this code runs, so the page loads before it signs in.
export default {
  fetch(request, env) {
    return gate(request, { token: env.TOKEN }, (passed) => fileRoutes(passed, rules, r2Store(env.BUCKET)));
  },
} satisfies ExportedHandler<Env>;
