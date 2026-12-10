# Sync between devices through Cloudflare

Status: Decided, 2026-11-22. Roadmap milestone 7.

topdo keeps the list in one `todo.txt` on one computer. This design keeps
a copy on every device (the desktop, later the phone; see
[phone.md](phone.md)) and syncs the copies through a small server on
Cloudflare. Each device keeps working offline and syncs when it can.

**Cloudflare Workers** run small JavaScript programs on Cloudflare's
servers; **R2** is Cloudflare's file storage. A Worker in front of an R2
bucket is a tiny private web service. Both have free tiers far above
what one todo list needs.

## Decision: a dumb server, a merge on the client

```
 desktop                       Cloudflare                     phone
 todo.txt  --sync-->  Worker  <-->  R2: todo.txt  <--sync--  todo.txt
 base.txt             (auth,        (one file,               base.txt
                       ETag)         one version)
```

The server stores one file and refuses to overwrite a version it
doesn't expect. All the logic, the merge included, stays in topdo's C++
`core`, where the format rules already live.

### The server

The Worker offers one resource, `/todo.txt`, behind a secret token
(and, the same way, `/ddl.txt` for deadlines, `/time.txt` for the
timer, `/projects.txt` for the projects' outcomes, `/journal/` for
the journal and `/phone/` for the phone's daily activity; see
[deadlines.md](deadlines.md#sync),
[timer.md](timer.md), [project-page.md](project-page.md),
[wrapup.md](wrapup.md#sync) and [phone.md](phone.md#sync)):

| Request | Answer |
|---|---|
| `GET /todo.txt` | the file and its version (the R2 `ETag`); 404 if there is none yet |
| `PUT /todo.txt` with `If-Match: <version>` | 200 and the new version, or 412 if the file has changed since that version |
| `PUT /todo.txt` with `If-None-Match: *` | creates the file; 412 if it exists |
| no or a wrong `Authorization: Bearer <token>`, and no sign-in cookie | 401 |
| `POST /_auth/login` with `{"token": "<token>"}` | 200 and an HttpOnly cookie, kept 30 days, that stands in for the token; 401 if wrong. The web page uses it ([web.md](web.md#files-and-sync)) |

The protocol is [research-kit](https://www.npmjs.com/package/research-kit)'s
`filestore`, which was taken from this Worker; `worker/src/index.ts` gives
it the file names. The token check is research-kit's `gate`.

R2's conditional write makes the check atomic: `onlyIf: {etagMatches}`
for an update, `onlyIf: {etagDoesNotMatch: "*"}` for a new file. So two
devices can never both overwrite the same version, nor both create the
file.

### A sync, step by step

Each device keeps the last version it agreed on with the server: its
text in `~/.local/state/topdo/base.txt` and its `ETag` in `version`.
`ddl.txt` has its own, `ddl-base.txt` and `ddl-version`, `time.txt`
`time-base.txt` and `time-version`, and `projects.txt`
`projects-base.txt` and `projects-version`: the files sync
one after the other, each with the steps below, and a file on the
server is named as on the device.

1. `GET` the server's file.
2. Merge three texts: the base, the local file, the server's file.
3. If the merge changed the local file, save it with the store's
   `update()`, which starts from the file on disk, as every edit does.
   The server's file becomes the base: the local file holds it now,
   even if the next step fails.
4. If the merge differs from the server's file, `PUT` it with
   `If-Match` set to the version from step 1. On 412, start again at 1.
5. The merge becomes the new base.

Step 3 matters when the write fails or must be retried. A merge from
an older base would take the server's later edit of a line, made after
the file took in an earlier one, for a conflict, and keep both.

### The merge: line by line, never losing a line

A todo.txt file is a list of independent lines, so a three-way merge of
lines does what a user expects:

- A line changed or removed on one side only takes that side's change.
- A line added on either side is kept, in its place.
- A line changed on one side, next to lines added on the other, takes
  both: the change, and the added lines before or after it. Ticking the
  last todo on the phone while the desktop appends one gives
  `x 2026-11-29 T`, then `N`, not a second `T`.
- A line changed differently on both sides keeps **both** versions, next
  to each other. The user sees a duplicate and deletes one; nothing is
  lost silently.
- A line changed on one side and kept on the other comes back only in
  its new version, even when the other side changed the line next to
  it. Lines keep their order: the merge moves no line.

`merge3(base, local, remote) -> Document` is a pure function in `core`,
with property tests:

- `merge3(b, b, r) == r` and `merge3(b, l, b) == l`.
- Every line that is in `local` or `remote` but not in `base` is in the
  result.

### When a device syncs

- The widget: at start, a few seconds after each edit, and every minute.
- `topdo sync`: once, from the command line or a script, `todo.txt`,
  then `ddl.txt`, `time.txt` and `projects.txt`, then the journal
  ([wrapup.md](wrapup.md#sync)).
- The CLI's other commands and `topdo mcp` don't sync themselves; the
  widget picks up their edits from the file.

### Configuration

| Where | What |
|---|---|
| `topdo.conf`: `sync=https://topdo.<account>.workers.dev` | the Worker's address; no key, no sync |
| `~/.config/topdo/token` (mode 600) | the secret token |

The token lives in its own file, so `topdo.conf` can sit in a dotfiles
repository without leaking it.

### Code

```
src/core/merge.{h,cpp}     merge3(): pure, with property tests
src/sync/                  SyncClient: GET/PUT with Qt Network, the base file
src/cli/                   topdo sync
src/qml/                   Sync: the widget syncs; the badge shows "offline" or "sync failed"
worker/                    the Worker (JavaScript), its wrangler.toml and tests
```

## Rejected options

| Option | Why not |
|---|---|
| Syncthing | Peer to peer: both devices must be online at once; on Android it fights the storage permissions |
| Sync edits, not files (an edit log) | More state and a second format to keep forever; a line merge gives the same result for todo.txt |
| Merge on the server | Puts the format rules into JavaScript, a second home for the contract |
| The server keeps every version | Not needed for the merge; R2 can turn on object versioning later as a backup |

## Open questions

- **End-to-end encryption.** As designed, the list is readable by
  whoever controls the Cloudflare account. Encrypting the file on the
  device (a key in the token file) would hide it from Cloudflare too,
  at the cost of a key to carry to every device.
- Should a sync conflict (step 4 failing three times) show in the badge?
