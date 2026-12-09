// The rows of a view, under a heading for each group, as the panel's todo column shows them.
// While a filter is typed the headings go, as in the panel.
import type { Row } from "./topdo";
import { TodoRow } from "./TodoRow";

interface Props {
  rows: Row[];
  today: string;
  filtering: boolean;
  showPlanned: boolean;
  onTick(row: Row): void;
  onEdit(row: Row, text: string): void;
  onSubtask(row: Row, text: string): void;
  onRemove(row: Row): void;
}

export function TodoList({ rows, today, filtering, showPlanned, onTick, onEdit, onSubtask, onRemove }: Props) {
  return (
    <ul>
      {rows.map((row, index) => {
        const heading = !filtering && row.section !== "" && row.section !== rows[index - 1]?.section;
        return [
          heading && (
            <li key={`+${row.section}`} className="mt-4 mb-1 px-2 font-mono text-xs tracking-widest text-dim">
              {row.section.toUpperCase()}
            </li>
          ),
          <TodoRow
            key={row.number}
            row={row}
            today={today}
            showPlanned={showPlanned}
            onTick={() => onTick(row)}
            onEdit={(text) => onEdit(row, text)}
            onSubtask={(text) => onSubtask(row, text)}
            onRemove={() => onRemove(row)}
          />,
        ];
      })}
    </ul>
  );
}
