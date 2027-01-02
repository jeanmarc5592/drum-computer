// Pure functions behind the pattern editor (docs/PLAN_M3.md). Patterns are never changed in
// place: every edit returns a new pattern, or the same one when nothing changes.

import {
  patternLimits,
  type Pattern,
  type PatternHit,
  type TimeSignature,
} from '../../bridge/messages';
import { gmPads, type GmPad } from '../kit/gmPads';

export const defaultVelocity = 100;

export interface Resolution {
  label: string;
  ticks: number;
}

const quarter = patternLimits.ticksPerQuarterNote;

export const resolutions: readonly Resolution[] = [
  { label: '1/8', ticks: quarter / 2 },
  { label: '1/16', ticks: quarter / 4 },
  { label: '1/32', ticks: quarter / 8 },
  { label: '1/8 triplets', ticks: quarter / 3 },
  { label: '1/16 triplets', ticks: quarter / 6 },
];

export function ticksPerBar(timeSignature: TimeSignature): number {
  return (timeSignature.numerator * 4 * quarter) / timeSignature.denominator;
}

export function barCount(pattern: Pattern): number {
  return Math.round(pattern.lengthInTicks / ticksPerBar(pattern.timeSignature));
}

/** One beat as the grid shows it: a denominator note, or the group of three eighths that 6/8, 9/8
    and 12/8 stress. Other x/8 time signatures keep their eighths, as their grouping depends on
    the groove. */
function ticksPerBeat({ numerator, denominator }: TimeSignature): number {
  const note = (4 * quarter) / denominator;
  return denominator === 8 && [6, 9, 12].includes(numerator) ? 3 * note : note;
}

export interface GridLine {
  tick: number;
  /** The line starts a bar, not only a beat. */
  bar: boolean;
}

/** The bar and beat lines from one tick to another, both included. */
export function gridLines(pattern: Pattern, firstTick: number, lastTick: number): GridLine[] {
  const barTicks = ticksPerBar(pattern.timeSignature);
  const beatTicks = ticksPerBeat(pattern.timeSignature);
  const end = Math.min(lastTick, pattern.lengthInTicks);
  const lines: GridLine[] = [];
  for (let tick = Math.ceil(firstTick / beatTicks) * beatTicks; tick <= end; tick += beatTicks)
    lines.push({ tick, bar: tick % barTicks === 0 });
  return lines;
}

/** Every other beat has a second shade, starting again at each bar. */
export function isShadedBeat(timeSignature: TimeSignature, tick: number): boolean {
  const tickInBar = tick % ticksPerBar(timeSignature);
  return Math.floor(tickInBar / ticksPerBeat(timeSignature)) % 2 === 1;
}

/** Cells of stepTicks each; when they do not divide the pattern, the last cell is shorter. */
export function stepCount(pattern: Pattern, stepTicks: number): number {
  return Math.ceil(pattern.lengthInTicks / stepTicks);
}

export function cellRange(
  pattern: Pattern,
  step: number,
  stepTicks: number,
): { start: number; end: number } {
  const start = step * stepTicks;
  return { start, end: Math.min(start + stepTicks, pattern.lengthInTicks) };
}

/** Indexes of the note's hits within the cell. */
export function hitsInCell(
  pattern: Pattern,
  note: number,
  step: number,
  stepTicks: number,
): number[] {
  const { start, end } = cellRange(pattern, step, stepTicks);
  const indexes: number[] = [];
  pattern.hits.forEach((hit, index) => {
    if (hit.note === note && hit.tick >= start && hit.tick < end) indexes.push(index);
  });
  return indexes;
}

function insertSorted(hits: readonly PatternHit[], hit: PatternHit): PatternHit[] {
  const index = hits.findIndex((existing) => existing.tick > hit.tick);
  const result = [...hits];
  result.splice(index === -1 ? hits.length : index, 0, hit);
  return result;
}

/** Removes the note's hits in the cell, or adds one at the start of an empty cell. */
export function toggleCell(
  pattern: Pattern,
  note: number,
  step: number,
  stepTicks: number,
): Pattern {
  if (step < 0 || step >= stepCount(pattern, stepTicks)) return pattern;

  const inCell = hitsInCell(pattern, note, step, stepTicks);
  if (inCell.length > 0) {
    return { ...pattern, hits: pattern.hits.filter((_, index) => !inCell.includes(index)) };
  }

  if (pattern.hits.length >= patternLimits.maxHits) return pattern;
  const tick = cellRange(pattern, step, stepTicks).start;
  return {
    ...pattern,
    hits: insertSorted(pattern.hits, { tick, note, velocity: defaultVelocity }),
  };
}

function clampVelocity(velocity: number): number {
  return Math.min(127, Math.max(1, Math.round(velocity)));
}

export function setHitVelocity(pattern: Pattern, index: number, velocity: number): Pattern {
  const hit = pattern.hits[index];
  const clamped = clampVelocity(velocity);
  if (hit === undefined || hit.velocity === clamped) return pattern;
  return {
    ...pattern,
    hits: pattern.hits.map((existing, i) =>
      i === index ? { ...existing, velocity: clamped } : existing,
    ),
  };
}

/** Changes the velocity of the note's hits in the cell by delta. */
export function adjustVelocity(
  pattern: Pattern,
  note: number,
  step: number,
  stepTicks: number,
  delta: number,
): Pattern {
  const inCell = hitsInCell(pattern, note, step, stepTicks);
  if (inCell.length === 0) return pattern;
  return {
    ...pattern,
    hits: pattern.hits.map((hit, index) =>
      inCell.includes(index) ? { ...hit, velocity: clampVelocity(hit.velocity + delta) } : hit,
    ),
  };
}

export function newPattern(bars: number, timeSignature: TimeSignature): Pattern {
  return {
    name: 'Untitled',
    hits: [],
    lengthInTicks: bars * ticksPerBar(timeSignature),
    timeSignature,
  };
}

/** Sets the length to whole bars (1–64); hits in bars that are cut off are removed. */
export function resizePattern(pattern: Pattern, bars: number): Pattern {
  const clamped = Math.min(patternLimits.maxBars, Math.max(1, Math.round(bars)));
  const lengthInTicks = clamped * ticksPerBar(pattern.timeSignature);
  if (lengthInTicks === pattern.lengthInTicks) return pattern;
  return {
    ...pattern,
    lengthInTicks,
    hits: pattern.hits.filter((hit) => hit.tick < lengthInTicks),
  };
}

export interface EditorRow {
  note: number;
  name: string;
}

// Cymbals at the top, the kick at the bottom, as in drum editors.
const padOrder = [52, 57, 49, 51, 46, 42, 44, 48, 45, 43, 38, 36];

/** The GM pad rows plus a row for every other note in the pattern (at the top, highest first).
    padName names a pad row; by default its GM name (docs/PLAN_M7.md gives pads other names). */
export function editorRows(
  hits: readonly PatternHit[],
  padName: (pad: GmPad) => string = (pad) => pad.name,
): EditorRow[] {
  const padRows = padOrder.map((note) => {
    const pad = gmPads.find((candidate) => candidate.note === note);
    return { note, name: pad === undefined ? `Note ${String(note)}` : padName(pad) };
  });
  const extraNotes = [...new Set(hits.map((hit) => hit.note))]
    .filter((note) => !padOrder.includes(note))
    .sort((a, b) => b - a);
  return [...extraNotes.map((note) => ({ note, name: `Note ${String(note)}` })), ...padRows];
}
