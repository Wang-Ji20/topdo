// How the page words a todo's dates, as the panel does (Style.qml, dueLabel()). Presentation only:
// the dates themselves come from core.

export type Tone = "late" | "soon" | "mid";

export interface Label {
  text: string;
  tone: Tone;
}

function dayOf(key: string): Date {
  const [year, month, day] = key.split("-").map(Number);
  return new Date(year, month - 1, day);
}

function daysBetween(from: string, to: string): number {
  return Math.round((dayOf(to).getTime() - dayOf(from).getTime()) / 86_400_000);
}

// A due date: "2 days late", "yesterday", "today", "tomorrow", a weekday, or "3 Dec".
export function dueLabel(due: string, today: string): Label {
  const days = daysBetween(today, due);
  if (days < -1) {
    return { text: `${-days} days late`, tone: "late" };
  }
  if (days === -1) {
    return { text: "yesterday", tone: "late" };
  }
  if (days <= 1) {
    return { text: days === 0 ? "today" : "tomorrow", tone: "soon" };
  }
  const day = dayOf(due);
  if (days < 7) {
    return { text: day.toLocaleDateString(undefined, { weekday: "long" }), tone: "mid" };
  }
  return { text: day.toLocaleDateString(undefined, { day: "numeric", month: "short" }), tone: "mid" };
}

// A later todo's start date and a repeat: "from Sun 29 Nov", "↻ 1w".
export function laterLabel(start: string | null, repeat: string): string {
  const parts: string[] = [];
  if (start !== null) {
    const day = dayOf(start).toLocaleDateString(undefined, { weekday: "short", day: "numeric", month: "short" });
    parts.push(`from ${day}`);
  }
  if (repeat !== "") {
    parts.push(`↻ ${repeat}`);
  }
  return parts.join("  ");
}
