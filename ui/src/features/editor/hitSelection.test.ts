import { describe, expect, it } from 'vitest';
import type { Pattern } from '../../bridge/messages';
import { allHits, dragTicks, hitKey, hitsInRect, moveHits, removeHits } from './hitSelection';

const rows = [
  { note: 42, name: 'Hi-hat closed' },
  { note: 38, name: 'Snare' },
  { note: 36, name: 'Kick' },
];

const pattern: Pattern = {
  name: 'Test',
  hits: [
    { tick: 0, note: 36, velocity: 100 },
    { tick: 0, note: 42, velocity: 80 },
    { tick: 250, note: 42, velocity: 60 }, // off the grid by 10 ticks
    { tick: 960, note: 38, velocity: 110 },
  ],
  lengthInTicks: 3840,
  timeSignature: { numerator: 4, denominator: 4 },
};

describe('hitsInRect', () => {
  it('finds the hits in the rows and ticks of a rectangle drawn either way', () => {
    expect(hitsInRect(pattern, rows, { rowFrom: 0, rowTo: 1, tickFrom: 0, tickTo: 960 })).toEqual([
      '0:42',
      '250:42',
    ]);
    expect(hitsInRect(pattern, rows, { rowFrom: 2, rowTo: 0, tickFrom: 1200, tickTo: 0 })).toEqual(
      allHits(pattern),
    );
  });
});

describe('dragTicks', () => {
  it('snaps to whole grid steps, or single ticks with Alt', () => {
    expect(dragTicks(30, 240, false)).toBe(240); // 1.25 cells
    expect(dragTicks(40, 240, false)).toBe(480);
    expect(dragTicks(30, 240, true)).toBe(300);
    expect(dragTicks(-13, 240, false)).toBe(-240);
  });
});

describe('moveHits', () => {
  it('moves the selection, keeps velocities and the offset from the grid', () => {
    const { pattern: moved, keys } = moveHits(pattern, ['0:42', '250:42'], rows, 480, 0);
    expect(moved.hits).toEqual([
      { tick: 0, note: 36, velocity: 100 },
      { tick: 480, note: 42, velocity: 80 },
      { tick: 730, note: 42, velocity: 60 },
      { tick: 960, note: 38, velocity: 110 },
    ]);
    expect(keys).toEqual(['480:42', '730:42']);
  });

  it('moves between rows and replaces a hit of the same pad at the same tick', () => {
    const { pattern: moved, keys } = moveHits(pattern, ['0:42'], rows, 0, 2);
    expect(moved.hits).toEqual([
      { tick: 0, note: 36, velocity: 80 },
      { tick: 250, note: 42, velocity: 60 },
      { tick: 960, note: 38, velocity: 110 },
    ]);
    expect(keys).toEqual(['0:36']);
  });

  it('stops at the pattern edges and the first and last row', () => {
    expect(moveHits(pattern, ['960:38'], rows, 9999, 5).pattern.hits.at(-1)).toEqual({
      tick: 3839,
      note: 36,
      velocity: 110,
    });
    expect(moveHits(pattern, ['250:42'], rows, -9999, -1).keys).toEqual(['0:42']);
    const unchanged = moveHits(pattern, ['0:36'], rows, -240, 1);
    expect(unchanged.pattern).toBe(pattern);
    expect(unchanged.keys).toEqual(['0:36']);
  });

  it('leaves the pattern alone when nothing is selected', () => {
    expect(moveHits(pattern, [], rows, 240, 0)).toEqual({ pattern, keys: [] });
  });
});

describe('removeHits', () => {
  it('removes the selected hits', () => {
    expect(removeHits(pattern, ['0:36', '960:38']).hits.map(hitKey)).toEqual(['0:42', '250:42']);
    expect(removeHits(pattern, [])).toBe(pattern);
  });
});
