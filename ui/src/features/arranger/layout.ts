// Sizes of the arranger timeline (docs/BRAND.md, docs/PLAN_M5.md).

import type { CSSProperties } from 'react';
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

const mainBarEvery = 4;
/** Below this zoom there is only room for the main lines. */
const minZoomForEveryBar = 16;

/** Bars 1, 5, 9 and so on have a main line. */
export function isMainBar(bar: number): boolean {
  return bar % mainBarEvery === 0;
}

/** The bar lines of a lane, as a repeating background: it lies behind the clips and sections,
    takes no pointer events and adds no elements, however long the song is. */
export function laneGrid(zoom: number): CSSProperties {
  // The line stands inside its tile and the tiles are moved back by as much: WebKit draws a line
  // that starts at the edge of a tile with gaps.
  const inset = zoom / 2;
  const line = (color: string, width: number) =>
    `linear-gradient(to right, transparent ${String(inset)}px, ${color} ${String(inset)}px ${String(inset + width)}px, transparent ${String(inset + width)}px)`;
  const main = { image: line('var(--color-ink-faint)', 2), every: mainBarEvery };
  const thin = { image: line('var(--color-bar-line)', 1), every: 1 };
  // The first layer is on top.
  const layers = zoom < minZoomForEveryBar ? [main] : [main, thin];
  return {
    backgroundImage: layers.map((layer) => layer.image).join(', '),
    backgroundSize: layers.map((layer) => `${String(layer.every * zoom)}px 100%`).join(', '),
    backgroundPosition: `-${String(inset)}px 0`,
  };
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
