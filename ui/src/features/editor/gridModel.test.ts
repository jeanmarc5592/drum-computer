import { describe, expect, it } from 'vitest';
import type { Pattern } from '../../bridge/messages';
import {
  adjustVelocity,
  barCount,
  cellRange,
  defaultVelocity,
  editorRows,
  gridLines,
  hitsInCell,
  isShadedBeat,
  newPattern,
  resizePattern,
  resolutions,
  setHitVelocity,
  stepCount,
  ticksPerBar,
  toggleCell,
} from './gridModel';

const fourFour = { numerator: 4, denominator: 4 };

function pattern(hits: Pattern['hits'] = [], bars = 1, timeSignature = fourFour): Pattern {
  return { name: 'Test', hits, lengthInTicks: bars * ticksPerBar(timeSignature), timeSignature };
}

describe('ticksPerBar and barCount', () => {
  it('measures bars in ticks', () => {
    expect(ticksPerBar(fourFour)).toBe(3840);
    expect(ticksPerBar({ numerator: 7, denominator: 8 })).toBe(3360);
    expect(ticksPerBar({ numerator: 3, denominator: 16 })).toBe(720);
    expect(barCount(pattern([], 3))).toBe(3);
  });
});

describe('resolutions and steps', () => {
  it('has straight and triplet resolutions', () => {
    expect(resolutions.map((resolution) => [resolution.label, resolution.ticks])).toEqual([
      ['1/8', 480],
      ['1/16', 240],
      ['1/32', 120],
      ['1/8 triplets', 320],
      ['1/16 triplets', 160],
    ]);
  });

  it('counts the steps of a pattern, with a shorter last cell when they do not divide', () => {
    expect(stepCount(pattern([], 2), 240)).toBe(32);
    expect(stepCount(pattern([], 1), 160)).toBe(24);
    const sevenEight = pattern([], 1, { numerator: 7, denominator: 8 });
    expect(stepCount(sevenEight, 320)).toBe(11); // 3360 / 320 = 10.5
    expect(cellRange(sevenEight, 10, 320)).toEqual({ start: 3200, end: 3360 });
  });
});

describe('gridLines', () => {
  /** The eighths (from 1) at which the lines of one bar stand. */
  function eighths(numerator: number): number[] {
    const oneBar = pattern([], 1, { numerator, denominator: 8 });
    return gridLines(oneBar, 0, oneBar.lengthInTicks - 1).map(({ tick }) => tick / 480 + 1);
  }

  it('marks every bar and every beat, including the end of the pattern', () => {
    expect(gridLines(pattern([], 2), 0, 7680)).toEqual([
      { tick: 0, bar: true },
      { tick: 960, bar: false },
      { tick: 1920, bar: false },
      { tick: 2880, bar: false },
      { tick: 3840, bar: true },
      { tick: 4800, bar: false },
      { tick: 5760, bar: false },
      { tick: 6720, bar: false },
      { tick: 7680, bar: true },
    ]);
  });

  it('groups three eighths to a beat in 6/8, 9/8 and 12/8', () => {
    expect(eighths(6)).toEqual([1, 4]);
    expect(eighths(9)).toEqual([1, 4, 7]);
    expect(eighths(12)).toEqual([1, 4, 7, 10]);
  });

  it('marks every eighth in the other x/8 time signatures', () => {
    expect(eighths(3)).toEqual([1, 2, 3]);
    expect(eighths(5)).toEqual([1, 2, 3, 4, 5]);
    expect(eighths(7)).toEqual([1, 2, 3, 4, 5, 6, 7]);
  });

  it('gives only the lines between two ticks, and none after the pattern', () => {
    expect(gridLines(pattern([], 2), 1000, 3840)).toEqual([
      { tick: 1920, bar: false },
      { tick: 2880, bar: false },
      { tick: 3840, bar: true },
    ]);
    expect(gridLines(pattern([], 1), 2880, 9999).map(({ tick }) => tick)).toEqual([2880, 3840]);
  });
});

describe('isShadedBeat', () => {
  /** One character per step: # for a shaded cell. */
  function shading(numerator: number, denominator: number, stepTicks: number, bars = 1): string {
    const signature = { numerator, denominator };
    const steps = stepCount(pattern([], bars, signature), stepTicks);
    return Array.from({ length: steps }, (_, step) =>
      isShadedBeat(signature, step * stepTicks) ? '#' : '.',
    ).join('');
  }

  it('shades every other beat', () => {
    expect(shading(4, 4, 240)).toBe('....####....####');
    expect(shading(4, 4, 320)).toBe('...###...###');
    expect(shading(6, 8, 240)).toBe('......######');
    expect(shading(5, 8, 240)).toBe('..##..##..');
  });

  it('starts again at each bar, so beat 1 always looks the same', () => {
    expect(shading(3, 4, 480, 2)).toBe('..##....##..');
    expect(shading(9, 8, 480, 2)).toBe('...###......###...');
  });
});

describe('hitsInCell', () => {
  it('finds the hits of a note within a cell, including off-grid ones', () => {
    const hits = [
      { tick: 0, note: 36, velocity: 100 },
      { tick: 0, note: 42, velocity: 100 },
      { tick: 250, note: 36, velocity: 90 },
      { tick: 479, note: 36, velocity: 80 },
    ];
    expect(hitsInCell(pattern(hits), 36, 0, 240)).toEqual([0]);
    expect(hitsInCell(pattern(hits), 36, 1, 240)).toEqual([2, 3]);
    expect(hitsInCell(pattern(hits), 38, 1, 240)).toEqual([]);
  });
});

describe('toggleCell', () => {
  it('adds a hit at the start of an empty cell, keeping the hits sorted', () => {
    const before = pattern([
      { tick: 0, note: 36, velocity: 100 },
      { tick: 960, note: 38, velocity: 100 },
    ]);
    const after = toggleCell(before, 42, 2, 240);
    expect(after.hits).toEqual([
      { tick: 0, note: 36, velocity: 100 },
      { tick: 480, note: 42, velocity: defaultVelocity },
      { tick: 960, note: 38, velocity: 100 },
    ]);
    expect(before.hits).toHaveLength(2); // unchanged
  });

  it('removes every hit of the note in a filled cell', () => {
    const before = pattern([
      { tick: 250, note: 36, velocity: 90 },
      { tick: 300, note: 36, velocity: 80 },
      { tick: 300, note: 42, velocity: 80 },
    ]);
    expect(toggleCell(before, 36, 1, 240).hits).toEqual([{ tick: 300, note: 42, velocity: 80 }]);
  });

  it('adds nothing beyond the hit limit', () => {
    const full = pattern(
      Array.from({ length: 20000 }, () => ({ tick: 0, note: 36, velocity: 100 })),
      1,
    );
    expect(toggleCell(full, 38, 1, 240)).toBe(full);
  });

  it('ignores steps outside the pattern', () => {
    const empty = pattern();
    expect(toggleCell(empty, 36, 16, 240)).toBe(empty);
    expect(toggleCell(empty, 36, -1, 240)).toBe(empty);
  });
});

describe('velocities', () => {
  const hits = [
    { tick: 0, note: 36, velocity: 100 },
    { tick: 240, note: 36, velocity: 120 },
  ];

  it('sets the velocity of one hit, clamped to 1–127', () => {
    expect(setHitVelocity(pattern(hits), 1, 64).hits[1]?.velocity).toBe(64);
    expect(setHitVelocity(pattern(hits), 1, 200).hits[1]?.velocity).toBe(127);
    expect(setHitVelocity(pattern(hits), 0, 0).hits[0]?.velocity).toBe(1);
  });

  it('returns the same pattern when nothing changes', () => {
    const same = pattern(hits);
    expect(setHitVelocity(same, 0, 100)).toBe(same);
    expect(setHitVelocity(same, 5, 10)).toBe(same);
  });

  it('adjusts the velocity of the hits in a cell', () => {
    expect(adjustVelocity(pattern(hits), 36, 1, 240, 10).hits[1]?.velocity).toBe(127);
    expect(adjustVelocity(pattern(hits), 36, 0, 240, -10).hits[0]?.velocity).toBe(90);
    const empty = pattern(hits);
    expect(adjustVelocity(empty, 38, 0, 240, 10)).toBe(empty);
  });
});

describe('newPattern and resizePattern', () => {
  it('creates an empty pattern of whole bars', () => {
    expect(newPattern(2, { numerator: 6, denominator: 8 })).toEqual({
      name: 'Untitled',
      hits: [],
      lengthInTicks: 5760,
      timeSignature: { numerator: 6, denominator: 8 },
    });
  });

  it('removes the hits of bars that are cut off', () => {
    const before = pattern(
      [
        { tick: 0, note: 36, velocity: 100 },
        { tick: 3840, note: 36, velocity: 100 },
        { tick: 8000, note: 36, velocity: 100 },
      ],
      3,
    );
    const shorter = resizePattern(before, 2);
    expect(shorter.lengthInTicks).toBe(7680);
    expect(shorter.hits).toHaveLength(2);
    expect(resizePattern(before, 4).lengthInTicks).toBe(15360);
  });

  it('keeps the bar count between 1 and 64', () => {
    expect(resizePattern(pattern(), 0).lengthInTicks).toBe(3840);
    expect(resizePattern(pattern(), 100).lengthInTicks).toBe(64 * 3840);
  });
});

describe('editorRows', () => {
  it('lists the GM pads with cymbals at the top and the kick at the bottom', () => {
    const rows = editorRows([]);
    expect(rows[0]?.name).toBe('China');
    expect(rows.at(-1)).toEqual({ note: 36, name: 'Kick' });
    expect(rows).toHaveLength(12);
  });

  it('adds a row for every other note in the pattern, at the top', () => {
    const rows = editorRows([
      { tick: 0, note: 39, velocity: 100 },
      { tick: 0, note: 81, velocity: 100 },
      { tick: 0, note: 36, velocity: 100 },
    ]);
    expect(rows.slice(0, 2)).toEqual([
      { note: 81, name: 'Note 81' },
      { note: 39, name: 'Note 39' },
    ]);
    expect(rows).toHaveLength(14);
  });
});
