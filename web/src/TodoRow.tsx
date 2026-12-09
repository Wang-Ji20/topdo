// One row of the todo list, as TodoRow.qml draws it: number, circle, priority, title, tags and
// dates. A click on the title edits the todo in place; + adds a subtask and × removes it.
import { useState } from "react";
import { dueLabel, laterLabel, type Tone } from "./labels";
import type { Row } from "./topdo";
import { TextBox } from "./TextBox";

const toneClass: Record<Tone, string> = { late: "text-late", soon: "text-soon", mid: "text-mid" };

interface Props {
  row: Row;
  today: string;
  showPlanned: boolean;
  onTick(): void;
  onEdit(text: string): void;
  onSubtask(text: string): void;
  onRemove(): void;
}

type Mode = "show" | "edit" | "subtask";

export function TodoRow({ row, today, showPlanned, onTick, onEdit, onSubtask, onRemove }: Props) {
  const [mode, setMode] = useState<Mode>("show");
  const due = row.due === null ? null : dueLabel(row.due, today);
  const later = laterLabel(row.start, row.repeat);
  const indent = { paddingLeft: `${row.depth * 1.6}rem` };

  if (mode === "edit") {
    return (
      <li className="py-1" style={indent}>
        <TextBox
          initial={row.editText}
          onDone={(text) => {
            setMode("show");
            if (text) onEdit(text);
          }}
        />
      </li>
    );
  }
  return (
    <li className="group">
      <div className="flex items-baseline gap-2.5 rounded-md px-2 py-1.5 hover:bg-ink/5" style={indent}>
        <span className="w-6 shrink-0 text-right font-mono text-xs text-dim">{row.number}</span>
        <button
          aria-label={row.done ? "untick" : "tick"}
          onClick={onTick}
          className={`size-3 shrink-0 translate-y-px rounded-full border-[1.5px] border-mid ${row.done ? "bg-mid" : ""}`}
        />
        <span className="w-2.5 shrink-0 font-mono text-xs font-bold text-accent">{row.priority}</span>
        <span
          onClick={() => setMode("edit")}
          className={`min-w-0 flex-1 cursor-text break-words ${row.done ? "text-dim line-through" : ""}`}
        >
          {row.title}
        </span>
        {row.tags.length > 0 && <span className="font-mono text-xs text-dim">{row.tags.join("  ")}</span>}
        {row.planned && showPlanned && <span className="font-mono text-xs text-accent">for today</span>}
        {due && <span className={`font-mono text-xs ${toneClass[due.tone]}`}>{due.text}</span>}
        {later && <span className="font-mono text-xs text-dim">{later}</span>}
        <span className="flex gap-1 opacity-0 group-hover:opacity-100">
          <button aria-label="add a subtask" onClick={() => setMode("subtask")} className="px-1 text-dim hover:text-ink">
            +
          </button>
          <button aria-label="remove" onClick={onRemove} className="px-1 text-dim hover:text-late">
            ×
          </button>
        </span>
      </div>
      {mode === "subtask" && (
        <div className="py-1" style={{ paddingLeft: `${(row.depth + 1) * 1.6 + 2.5}rem` }}>
          <TextBox
            initial=""
            placeholder="subtask"
            onDone={(text) => {
              setMode("show");
              if (text) onSubtask(text);
            }}
          />
        </div>
      )}
    </li>
  );
}
