import { describe, expect, it } from 'vitest';
import { barsInView, formatDuration, nextZoom, timelineBars } from './layout';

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

  it('formats durations as m:ss', () => {
    expect(formatDuration(69.4)).toBe('1:09');
    expect(formatDuration(0)).toBe('0:00');
  });
});
