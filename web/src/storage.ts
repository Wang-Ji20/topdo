// The page's files in IndexedDB, the browser's database for a site's data: the todo file, the
// last synced version of it (the base, docs/design/sync.md) and its ETag. "token" is where earlier
// versions kept the sync token; the page now only clears it (App.tsx). One
// object store of strings by name, so a sync that writes the base never touches the file.
export type Key = "file" | "base" | "version" | "token";

export interface Store {
  get(key: Key): Promise<string | null>;
  set(key: Key, value: string | null): Promise<void>;
}

const Database = "topdo";
const Files = "files";

function opened(): Promise<IDBDatabase> {
  return new Promise((resolve, reject) => {
    const request = indexedDB.open(Database, 1);
    request.onupgradeneeded = () => request.result.createObjectStore(Files);
    request.onsuccess = () => resolve(request.result);
    request.onerror = () => reject(request.error);
  });
}

function done<T>(request: IDBRequest<T>): Promise<T> {
  return new Promise((resolve, reject) => {
    request.onsuccess = () => resolve(request.result);
    request.onerror = () => reject(request.error);
  });
}

export async function browserStore(): Promise<Store> {
  const db = await opened();
  const files = (mode: IDBTransactionMode) => db.transaction(Files, mode).objectStore(Files);
  return {
    get: async (key) => ((await done(files("readonly").get(key))) as string | undefined) ?? null,
    set: async (key, value) => {
      const writing = files("readwrite");
      if (value === null) {
        await done(writing.delete(key));
      } else {
        await done(writing.put(value, key));
      }
    },
  };
}

// A store in memory, for the tests.
export function memoryStore(initial: Partial<Record<Key, string>> = {}): Store {
  const values = new Map<Key, string>(Object.entries(initial) as [Key, string][]);
  return {
    get: async (key) => values.get(key) ?? null,
    set: async (key, value) => {
      if (value === null) {
        values.delete(key);
      } else {
        values.set(key, value);
      }
    },
  };
}
