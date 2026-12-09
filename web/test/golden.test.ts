// The web bridge's golden files (tests/data/web/), from the page's side (docs/design/web.md,
// "Keeping both sides in step"):
// - core.wasm answers every request exactly as the file says, as tst_web checks the native build;
// - every request and answer has exactly the fields of the types in src/topdo.ts. The field maps
//   below are typed from those types, so tsc fails when a type gains or loses a field, and the
//   test fails when the JSON does.
import fs from "node:fs";
import path from "node:path";
import { beforeAll, describe, expect, test } from "vitest";
import createCore, { type CoreModule } from "../src/wasm/core.js";
import type { Edit, ErrorAnswer, FileAnswer, ListViewAnswer, ListViewRequest, ApplyEditRequest, MergeRequest, Row, Shown } from "../src/topdo";

const data = path.resolve(import.meta.dirname, "../../tests/data/web");

type Kind = "string" | "number" | "boolean" | "string|null" | "string[]" | "object" | "array";
type Fields<T> = { [K in keyof T]-?: Kind };

const rowFields: Fields<Row> = {
  number: "number", groupLine: "boolean", title: "string", text: "string", editText: "string",
  priority: "string", done: "boolean", depth: "number", section: "string", due: "string|null",
  tags: "string[]", planned: "boolean", foldable: "boolean", folded: "boolean", hidden: "number",
  project: "string", start: "string|null", repeat: "string",
};
const shownFields: Fields<Shown> = { done: "boolean", earlierDone: "boolean", later: "boolean" };
const answerFields = {
  listView: { rows: "array", later: "number", earlierDone: "number" } satisfies Fields<ListViewAnswer>,
  file: { file: "string" } satisfies Fields<FileAnswer>,
  error: { error: "string" } satisfies Fields<ErrorAnswer>,
};
// Requests as the golden files hold them: the file is in NAME.txt.
const requestFields = {
  listView: { call: "string", today: "string", view: "string", filter: "string", shown: "object", folds: "string" } satisfies Fields<Omit<ListViewRequest, "file">>,
  applyEdit: { call: "string", today: "string", view: "string", edit: "object" } satisfies Fields<Omit<ApplyEditRequest, "file">>,
  merge: { call: "string", base: "string", local: "string", remote: "string" } satisfies Fields<MergeRequest>,
};
const editFields: { [E in Edit as E["kind"]]: Fields<E> } = {
  add: { kind: "string", text: "string" },
  subtask: { kind: "string", number: "number", text: "string" },
  done: { kind: "string", number: "number", done: "boolean" },
  text: { kind: "string", number: "number", text: "string" },
  remove: { kind: "string", number: "number" },
};

function kindOf(value: unknown): Kind {
  if (Array.isArray(value)) return value.every((item) => typeof item === "string") ? "string[]" : "array";
  if (value === null) return "string|null";
  return typeof value as Kind;
}

function matches(kind: Kind, value: unknown): boolean {
  const actual = kindOf(value);
  if (kind === "string|null") return actual === "string" || actual === "string|null";
  if (kind === "array") return actual === "array" || actual === "string[]";
  return actual === kind;
}

// Exactly the fields of the map, each of its kind.
function expectFields(what: string, value: object, fields: Record<string, Kind>) {
  expect(Object.keys(value).sort(), what).toEqual(Object.keys(fields).sort());
  for (const [key, kind] of Object.entries(fields)) {
    expect(matches(kind, (value as Record<string, unknown>)[key]), `${what}.${key} is ${kind}`).toBe(true);
  }
}

function readJson(file: string): Record<string, unknown> {
  return JSON.parse(fs.readFileSync(path.join(data, file), "utf8"));
}

const names = fs.readdirSync(data).filter((file) => file.endsWith(".in.json")).map((file) => file.slice(0, -".in.json".length));

describe("the golden files", () => {
  let core: CoreModule;
  beforeAll(async () => {
    core = await createCore();
  });

  test("are there", () => expect(names.length).toBeGreaterThan(0));

  test.each(names)("%s: core.wasm answers as the file says", (name) => {
    const request = readJson(`${name}.in.json`);
    const file = path.join(data, `${name}.txt`);
    if (fs.existsSync(file)) request.file = fs.readFileSync(file, "utf8");
    const answer = JSON.parse(core.answer(JSON.stringify(request)));
    expect(answer).toEqual(readJson(`${name}.out.json`));
  });

  test.each(names)("%s: the request has the fields of its type", (name) => {
    const request = readJson(`${name}.in.json`);
    const call = request.call as keyof typeof requestFields;
    // A request the bridge must refuse may name no call it knows; its answer still has a type.
    if (!(call in requestFields)) return;
    expectFields(name, request, requestFields[call]);
    if (call === "listView") expectFields(`${name}.shown`, request.shown as object, shownFields);
    if (call === "applyEdit") {
      const edit = request.edit as { kind: keyof typeof editFields };
      if (edit.kind in editFields) expectFields(`${name}.edit`, edit, editFields[edit.kind]);
    }
  });

  test.each(names)("%s: the answer has the fields of its type", (name) => {
    const answer = readJson(`${name}.out.json`);
    const type = "error" in answer ? "error" : "rows" in answer ? "listView" : "file";
    expectFields(name, answer, answerFields[type]);
    for (const row of (answer.rows as object[] | undefined) ?? []) {
      expectFields(`${name}.rows[]`, row, rowFields);
    }
  });
});
