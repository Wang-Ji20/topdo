import { StrictMode } from "react";
import { createRoot } from "react-dom/client";
import { App } from "./App";
import "./index.css";
import { browserStore } from "./storage";
import { loadCore } from "./topdo";

const [core, store] = await Promise.all([loadCore(), browserStore()]);
createRoot(document.getElementById("root")!).render(
  <StrictMode>
    <App core={core} store={store} />
  </StrictMode>,
);
