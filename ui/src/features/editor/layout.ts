// Sizes shared by the bar ruler, the grid and the velocity lane, which scroll together.
export const cellWidth = 24;
export const rowHeight = 28;
export const laneHeight = 72;
/** Room beside the first and the last cell, for the outer half of the bar lines there. */
export const gridEdge = 1;
/** Steps rendered beyond the visible area on each side, so scrolling does not show gaps. */
export const overscanSteps = 8;

export interface StepRange {
  first: number;
  /** Exclusive. */
  end: number;
}

/** Where a tick lies in the ruler, the grid and the velocity lane, in px. */
export function xOfTick(tick: number, stepTicks: number): number {
  return gridEdge + (tick / stepTicks) * cellWidth;
}

/** The width of the ruler, the grid and the velocity lane for a pattern's length. */
export function gridWidth(lengthInTicks: number, stepTicks: number): number {
  return xOfTick(lengthInTicks, stepTicks) + gridEdge;
}

/** The steps to render for a scroll position; without a measured width (tests) 1200 px. */
export function visibleSteps(scrollLeft: number, viewportWidth: number, steps: number): StepRange {
  const width = viewportWidth > 0 ? viewportWidth : 1200;
  return {
    first: Math.max(0, Math.floor(scrollLeft / cellWidth) - overscanSteps),
    end: Math.min(steps, Math.ceil((scrollLeft + width) / cellWidth) + overscanSteps),
  };
}

/** The velocity (1–127) for a pointer at clientY in a lane spanning top to top + height. */
export function velocityFromPosition(clientY: number, top: number, height: number): number {
  const fraction = 1 - (clientY - top) / height;
  return Math.min(127, Math.max(1, Math.round(1 + fraction * 126)));
}
