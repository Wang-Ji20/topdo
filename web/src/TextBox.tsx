// A one-line text field that ends with Enter (the text) or Esc and leaving it (null). Enter while
// an input method composes a word, as pinyin does, belongs to the input method, not to the box.
import { useEffect, useRef, useState, type KeyboardEvent } from "react";

interface Props {
  initial: string;
  placeholder?: string;
  onDone(text: string | null): void;
}

export function TextBox({ initial, placeholder, onDone }: Props) {
  const [text, setText] = useState(initial);
  const input = useRef<HTMLInputElement>(null);
  useEffect(() => input.current?.focus(), []);

  const onKeyDown = (event: KeyboardEvent<HTMLInputElement>) => {
    if (event.nativeEvent.isComposing) return;
    if (event.key === "Enter") onDone(text.trim());
    if (event.key === "Escape") onDone(null);
  };
  return (
    <input
      ref={input}
      value={text}
      placeholder={placeholder}
      onChange={(event) => setText(event.target.value)}
      onKeyDown={onKeyDown}
      onBlur={() => onDone(null)}
      className="w-full rounded-md border border-hair bg-paper px-2 py-1 outline-none focus:border-accent"
    />
  );
}
