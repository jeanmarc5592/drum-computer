import { describe, expect, it } from 'vitest';
import { gmPads } from './gmPads';

// The table in docs/PLAN_M1.md; tests/engine/GmDrumMapTests.cpp checks the same table.
describe('gmPads', () => {
  it('matches the GM pad table of the plan', () => {
    expect(gmPads.map((pad) => [pad.name, pad.note])).toEqual([
      ['Kick', 36],
      ['Snare', 38],
      ['Hi-hat closed', 42],
      ['Hi-hat pedal', 44],
      ['Hi-hat open', 46],
      ['Tom 1', 48],
      ['Tom 2', 45],
      ['Floor tom', 43],
      ['Crash 1', 49],
      ['Crash 2', 57],
      ['Ride', 51],
      ['China', 52],
    ]);
  });

  it('uses every note once', () => {
    expect(new Set(gmPads.map((pad) => pad.note)).size).toBe(gmPads.length);
  });
});
