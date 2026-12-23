// Pointer drags with a small threshold, shared by the arranger and the pattern editor.

import type { PointerEvent as ReactPointerEvent } from 'react';

/** Pixels a pointer must move before a press becomes a drag. */
export const dragThreshold = 3;

interface DragHandlers {
  /** Called with the distance from the press once the pointer moved past the threshold. */
  move: (dx: number, dy: number, event: PointerEvent) => void;
  /** dragged is false for a plain click. */
  end?: (dragged: boolean, event: PointerEvent) => void;
}

/** Follows a pointer from a press until it is released. Window listeners keep the drag going
    when the pointer leaves the element. */
export function trackDrag(down: ReactPointerEvent, handlers: DragHandlers): void {
  const startX = down.clientX;
  const startY = down.clientY;
  let dragging = false;

  const handleMove = (event: PointerEvent) => {
    const dx = event.clientX - startX;
    const dy = event.clientY - startY;
    if (!dragging && Math.hypot(dx, dy) < dragThreshold) return;
    dragging = true;
    handlers.move(dx, dy, event);
  };
  const handleUp = (event: PointerEvent) => {
    window.removeEventListener('pointermove', handleMove);
    window.removeEventListener('pointerup', handleUp);
    window.removeEventListener('pointercancel', handleUp);
    handlers.end?.(dragging, event);
  };

  window.addEventListener('pointermove', handleMove);
  window.addEventListener('pointerup', handleUp);
  window.addEventListener('pointercancel', handleUp);
}

let dragCount = 0;

/** A new undo group for one drag, so the whole drag undoes in one step. */
export function nextDragGroup(name: string): string {
  dragCount += 1;
  return `${name}-${String(dragCount)}`;
}
