// The first visit: the sync token, as the phone app asks for it. The server is the page's own
// address, so the token is all there is to enter. The page signs in with it once and keeps no
// copy: the gate's cookie stands in for it.
import { useState } from "react";

export function Setup({ onToken, problem }: { onToken(token: string): void; problem: string }) {
  const [token, setToken] = useState("");
  return (
    <form
      className="mx-auto mt-24 flex max-w-md flex-col gap-4 px-6"
      onSubmit={(event) => {
        event.preventDefault();
        if (token.trim()) onToken(token.trim());
      }}
    >
      <h1 className="font-mono text-sm tracking-widest text-dim">TOPDO</h1>
      <p>Enter the sync token you set up with wrangler (see the user manual). This browser stays signed in for 30 days; it keeps no copy of the token.</p>
      <input
        type="password"
        autoFocus
        value={token}
        onChange={(event) => setToken(event.target.value)}
        placeholder="token"
        className="rounded-md border border-hair bg-paper px-2 py-1 outline-none focus:border-accent"
      />
      {problem && <p className="text-late">{problem}</p>}
      <button className="self-start rounded-md bg-accent px-3 py-1 text-paper">Connect</button>
    </form>
  );
}
