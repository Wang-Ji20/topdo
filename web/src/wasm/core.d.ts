// The types of core.js, which the core.wasm build writes here (see docs/user-manual.md, "Build the
// web page"): createCore() loads core.wasm and offers the web bridge's answer().
export interface CoreModule {
  answer(request: string): string;
}

export default function createCore(): Promise<CoreModule>;
