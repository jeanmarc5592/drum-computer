// Sizes of the arranger timeline (docs/BRAND.md, docs/PLAN_M5.md).

import { songLimits } from '../../bridge/messages';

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

/** A song length as m:ss. */
export function formatDuration(seconds: number): string {
  const whole = Math.round(seconds);
  return `${String(Math.floor(whole / 60))}:${String(whole % 60).padStart(2, '0')}`;
}
