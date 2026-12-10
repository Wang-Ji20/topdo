// The web page's todo column (docs/design/web.md): the input line, the list and the sync state.
// The file lives in IndexedDB; every edit reads it, has core.wasm edit it, saves it, and syncs a
// little later, as the widget does.
import { useCallback, useEffect, useMemo, useRef, useState, type KeyboardEvent } from "react";
import { Setup } from "./Setup";
import type { Store } from "./storage";
import { signIn, syncTodos, type SyncResult } from "./sync";
import { TodoList } from "./TodoList";
import { todayKey, type Core, type Edit, type Row } from "./topdo";

// As the widget: a sync a few seconds after an edit, and every minute.
const SettleMs = 3_000;
const EveryMs = 60_000;

type View = "" | "today";

// Tells the other tabs of the page that the file changed, so they show it.
const tabs = new BroadcastChannel("topdo");

export function App({ core, store }: { core: Core; store: Store }) {
  // undefined until the first sync answers; false when the server refused this browser.
  const [signedIn, setSignedIn] = useState<boolean | undefined>(undefined);
  const [setupProblem, setSetupProblem] = useState("");
  const [file, setFile] = useState("");
  const [view, setView] = useState<View>("");
  const [typed, setTyped] = useState("");
  const [showDone, setShowDone] = useState(false);
  const [sync, setSync] = useState<SyncResult | "syncing">("syncing");
  const [problem, setProblem] = useState("");
  const settle = useRef<number | undefined>(undefined);
  const today = todayKey();

  const reload = useCallback(async () => setFile((await store.get("file")) ?? ""), [store]);

  const syncNow = useCallback(async () => {
    setSync("syncing");
    const deps = { store, merge: core.merge, fetch: window.fetch.bind(window), server: location.origin };
    const result = await syncTodos(deps);
    setSync(result);
    // Offline, the list in IndexedDB stays in view; only a refusal asks for the token.
    setSignedIn(result !== "wrong token");
    await reload();
    tabs.postMessage("changed");
  }, [core, store, reload]);

  useEffect(() => {
    reload();
    tabs.onmessage = () => reload();
    (async () => {
      // Earlier versions of the page kept the token in IndexedDB. Sign in with it once, then
      // forget it; offline, keep it for the next visit.
      const old = await store.get("token");
      if (old !== null && (await signIn(window.fetch.bind(window), location.origin, old)) !== "offline") {
        await store.set("token", null);
      }
      await syncNow();
    })();
  }, [store, reload, syncNow]);

  useEffect(() => {
    if (!signedIn) return;
    const every = window.setInterval(syncNow, EveryMs);
    return () => window.clearInterval(every);
  }, [signedIn, syncNow]);

  const listed = useMemo(
    () => core.listView({ file, today, view, filter: typed.trim(), shown: { done: showDone, earlierDone: false, later: false }, folds: "" }),
    [core, file, today, view, typed, showDone],
  );

  // Reads the file again first: another tab or a sync may have changed it since it was shown.
  const edit = async (change: Edit) => {
    try {
      const current = (await store.get("file")) ?? "";
      const edited = core.applyEdit({ file: current, today, view, edit: change });
      await store.set("file", edited);
      setFile(edited);
      setProblem("");
      tabs.postMessage("changed");
      window.clearTimeout(settle.current);
      settle.current = window.setTimeout(syncNow, SettleMs);
    } catch (error) {
      setProblem(error instanceof Error ? error.message : String(error));
    }
  };

  const onInputKey = (event: KeyboardEvent<HTMLInputElement>) => {
    if (event.nativeEvent.isComposing) return;
    if (event.key === "Enter" && typed.trim()) {
      edit({ kind: "add", text: typed });
      setTyped("");
    }
    if (event.key === "Escape") setTyped("");
  };

  if (signedIn === undefined) return null;
  if (!signedIn) {
    return (
      <Setup
        problem={setupProblem}
        onToken={async (entered) => {
          const result = await signIn(window.fetch.bind(window), location.origin, entered);
          if (result !== "signed in") {
            setSetupProblem(result === "wrong token" ? "That is not the token." : `Could not sign in: ${result}.`);
            return;
          }
          setSetupProblem("");
          await syncNow();
        }}
      />
    );
  }
  const tabClass = (shown: boolean) => `font-mono text-xs tracking-widest ${shown ? "text-ink" : "text-dim hover:text-mid"}`;
  return (
    <main className="mx-auto max-w-2xl px-4 py-6">
      <header className="mb-4 flex items-center gap-5">
        <button className={tabClass(view === "")} onClick={() => setView("")}>TODO</button>
        <button className={tabClass(view === "today")} onClick={() => setView("today")}>TODAY</button>
        <label className="ml-auto flex items-center gap-1.5 font-mono text-xs text-dim">
          <input type="checkbox" checked={showDone} onChange={(event) => setShowDone(event.target.checked)} />
          done
        </label>
        <button onClick={syncNow} className={`font-mono text-xs ${sync === "synced" || sync === "syncing" ? "text-dim" : "text-late"}`}>
          {sync}
        </button>
      </header>
      <input
        autoFocus
        value={typed}
        onChange={(event) => setTyped(event.target.value)}
        onKeyDown={onInputKey}
        placeholder="type to filter, Enter to add"
        className="mb-3 w-full rounded-md border border-hair bg-paper px-3 py-2 outline-none focus:border-accent"
      />
      {problem && <p className="mb-2 font-mono text-xs text-late">{problem}</p>}
      <TodoList
        rows={listed.rows}
        today={today}
        filtering={typed.trim() !== ""}
        showPlanned={view !== "today"}
        onTick={(row: Row) => edit({ kind: "done", number: row.number, done: !row.done })}
        onEdit={(row, text) => edit({ kind: "text", number: row.number, text })}
        onSubtask={(row, text) => edit({ kind: "subtask", number: row.number, text })}
        onRemove={(row) => edit({ kind: "remove", number: row.number })}
      />
      {listed.rows.length === 0 && <p className="px-2 text-dim">{typed.trim() ? "no match" : "nothing to do"}</p>}
    </main>
  );
}
