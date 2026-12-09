// The web bridge's requests and answers (src/web/bridge.h), and the page's way to ask core.wasm.
// The golden files in tests/data/web/ hold these types and the C++ side to the same JSON; see
// test/golden.test.ts and docs/design/web.md, "Keeping both sides in step".
import createCore from "./wasm/core.js";

// One row of the todo column: a todo, or a folded group's line (src/core/listrows.h, RowShown).
export interface Row {
  number: number;
  groupLine: boolean;
  title: string;
  text: string;
  editText: string;
  priority: string;
  done: boolean;
  depth: number;
  section: string;
  due: string | null;
  tags: string[];
  planned: boolean;
  foldable: boolean;
  folded: boolean;
  hidden: number;
  project: string;
  start: string | null;
  repeat: string;
}

export interface Shown {
  done: boolean;
  earlierDone: boolean;
  later: boolean;
}

export type Edit =
  | { kind: "add"; text: string }
  | { kind: "subtask"; number: number; text: string }
  | { kind: "done"; number: number; done: boolean }
  | { kind: "text"; number: number; text: string }
  | { kind: "remove"; number: number };

export interface ListViewRequest {
  call: "listView";
  file: string;
  today: string;
  view: string;
  filter: string;
  shown: Shown;
  folds: string;
}

export interface ApplyEditRequest {
  call: "applyEdit";
  file: string;
  today: string;
  view: string;
  edit: Edit;
}

export interface MergeRequest {
  call: "merge";
  base: string;
  local: string;
  remote: string;
}

export type Request = ListViewRequest | ApplyEditRequest | MergeRequest;

export interface ListViewAnswer {
  rows: Row[];
  later: number;
  earlierDone: number;
}

export interface FileAnswer {
  file: string;
}

export interface ErrorAnswer {
  error: string;
}

export type Answer = ListViewAnswer | FileAnswer | ErrorAnswer;

// The bridge's calls, each throwing the bridge's error as an Error.
export interface Core {
  listView(request: Omit<ListViewRequest, "call">): ListViewAnswer;
  applyEdit(request: Omit<ApplyEditRequest, "call">): string;
  merge(base: string, local: string, remote: string): string;
}

function checked<T extends object>(answer: T | ErrorAnswer): T {
  if ("error" in answer) {
    throw new Error(answer.error);
  }
  return answer;
}

export async function loadCore(): Promise<Core> {
  const module = await createCore();
  const ask = (request: Request): Answer => JSON.parse(module.answer(JSON.stringify(request)));
  return {
    listView: (request) => checked(ask({ call: "listView", ...request }) as ListViewAnswer | ErrorAnswer),
    applyEdit: (request) => checked(ask({ call: "applyEdit", ...request }) as FileAnswer | ErrorAnswer).file,
    merge: (base, local, remote) => checked(ask({ call: "merge", base, local, remote }) as FileAnswer | ErrorAnswer).file,
  };
}

// Today in the browser's time zone, as the bridge reads it: YYYY-MM-DD.
export function todayKey(now: Date = new Date()): string {
  const month = String(now.getMonth() + 1).padStart(2, "0");
  const day = String(now.getDate()).padStart(2, "0");
  return `${now.getFullYear()}-${month}-${day}`;
}
