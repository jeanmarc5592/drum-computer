import { describe, expect, it } from 'vitest';
import {
  barsInView,
  formatDuration,
  isMainBar,
  laneGrid,
  nextZoom,
  timelineBars,
  zoomSteps,
} from './layout';

describe('arranger layout', () => {
  it('steps the zoom between 8 and 64 pixels per bar', () => {
    expect(nextZoom(20, 1)).toBe(28);
    expect(nextZoom(20, -1)).toBe(16);
    expect(nextZoom(64, 1)).toBe(64);
    expect(nextZoom(8, -1)).toBe(8);
    expect(nextZoom(30, -1)).toBe(28);
  });

  it('makes the timeline the song plus 16 bars, at least the view, at most 1000 bars', () => {
    expect(timelineBars(48, 0, 20)).toBe(64);
    expect(timelineBars(0, 112 + 400, 20)).toBe(21);
    expect(timelineBars(995, 0, 20)).toBe(1000);
  });

  it('finds the bars in view with one bar to spare on each side', () => {
    expect(barsInView(200, 400, 20, 100)).toEqual({ first: 9, last: 31 });
    expect(barsInView(0, 400, 20, 10)).toEqual({ first: 0, last: 10 });
  });

  it('has a main line at every fourth bar: 1, 5, 9 and so on', () => {
    const bars = Array.from({ length: 13 }, (_, bar) => bar);
    expect(bars.filter(isMainBar).map((bar) => bar + 1)).toEqual([1, 5, 9, 13]);
  });

  it('repeats the main lines every 4 bars and, from 16 pixels per bar, a thin line every bar', () => {
    const distances = zoomSteps.map((zoom) => [zoom, laneGrid(zoom).backgroundSize]);
    expect(distances).toEqual([
      [8, '32px 100%'],
      [12, '48px 100%'],
      [16, '64px 100%, 16px 100%'],
      [20, '80px 100%, 20px 100%'],
      [28, '112px 100%, 28px 100%'],
      [40, '160px 100%, 40px 100%'],
      [52, '208px 100%, 52px 100%'],
      [64, '256px 100%, 64px 100%'],
    ]);
  });

  it('starts no line at the edge of its tile, where WebKit would draw it with gaps', () => {
    for (const zoom of zoomSteps) {
      const { backgroundImage, backgroundPosition } = laneGrid(zoom);
      const starts = [...String(backgroundImage).matchAll(/var\(--color-[a-z-]+\) (\d+)px/g)];
      expect(starts.length).toBeGreaterThan(0);
      for (const [, start] of starts) {
        expect(Number(start)).toBeGreaterThan(0);
        // Moved back by as much, so the line stands exactly where the bar starts.
        expect(backgroundPosition).toBe(`-${String(start)}px 0`);
      }
    }
  });

  it('formats durations as m:ss', () => {
    expect(formatDuration(69.4)).toBe('1:09');
    expect(formatDuration(0)).toBe('0:00');
  });
});
