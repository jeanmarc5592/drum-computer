// Sizes of the arranger timeline (docs/BRAND.md, docs/PLAN_M5.md).

import { songLimits } from '../../bridge/messages';
import type { PointerEvent as ReactPointerEvent } from 'react';

export const laneLabelWidth = 112;
export const rulerHeight = 20;
export const sectionLaneHeight = 40;
export const grooveLaneHeight = 96;
export const tempoLaneHeight = 40;
export const timeLaneHeight = 28;
export const laneGap = 6;

/** Bars shown after the song's end, room to place new clips. */
export const spareBars = 16;

/** The zoom buttons step through these pixels per bar. */
export const zoomSteps = [8, 12, 16, 20, 28, 40, 52, 64] as const;

export function nextZoom(current: number, direction: 1 | -1): number {
  if (direction === 1) return zoomSteps.find((step) => step > current) ?? current;
  return [...zoomSteps].reverse().find((step) => step < current) ?? current;
}

/** How many bars the timeline is wide: the song plus spare bars, at least the view. */
export function timelineBars(songBars: number, viewWidth: number, zoom: number): number {
  const inView = Math.ceil(Math.max(0, viewWidth - laneLabelWidth) / zoom) + 1;
  return Math.min(songLimits.maxBars, Math.max(songBars + spareBars, inView));
}

/** The first and last bar (exclusive) that are at least partly in view. */
export function barsInView(
  scrollLeft: number,
  viewWidth: number,
  zoom: number,
  totalBars: number,
): { first: number; last: number } {
  const first = Math.max(0, Math.floor(scrollLeft / zoom) - 1);
  const width = viewWidth > 0 ? viewWidth : 1600;
  return { first, last: Math.min(totalBars, Math.ceil((scrollLeft + width) / zoom) + 1) };
}

let dragCount = 0;

/** A new undo group for one drag, so the whole drag undoes in one step. */
export function nextDragGroup(name: string): string {
  dragCount += 1;
  return `${name}-${String(dragCount)}`;
}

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

/** A song length as m:ss. */
export function formatDuration(seconds: number): string {
  const whole = Math.round(seconds);
  return `${String(Math.floor(whole / 60))}:${String(whole % 60).padStart(2, '0')}`;
}
