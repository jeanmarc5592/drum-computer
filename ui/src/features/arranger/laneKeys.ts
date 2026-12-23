// Keyboard rules shared by the Sections and Grooves lanes (docs/PLAN_M5.md).

export type LaneAction =
  | { kind: 'select'; index: number }
  | { kind: 'move'; delta: number }
  | { kind: 'resize'; delta: number }
  | { kind: 'open' }
  | { kind: 'remove' };

/** What a key does in a lane whose items are in order; current is the selected item's index. */
export function laneAction(
  event: { key: string; altKey: boolean; shiftKey: boolean },
  current: number,
  count: number,
): LaneAction | null {
  const step = event.key === 'ArrowRight' ? 1 : event.key === 'ArrowLeft' ? -1 : 0;
  if (step !== 0) {
    if (event.altKey && event.shiftKey) return current < 0 ? null : { kind: 'resize', delta: step };
    if (event.altKey) return current < 0 ? null : { kind: 'move', delta: step };
    if (count === 0) return null;
    const index = current < 0 ? 0 : Math.min(count - 1, Math.max(0, current + step));
    return { kind: 'select', index };
  }
  if (event.key === 'Enter') return current < 0 ? null : { kind: 'open' };
  if (event.key === 'Delete' || event.key === 'Backspace')
    return current < 0 ? null : { kind: 'remove' };
  return null;
}
