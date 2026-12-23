// Pure functions for selecting and moving hits in the pattern editor (docs/PLAN_M5.md). Hits have
// no identity of their own: a hit is named by its tick and note, which are unique, because a
// moved hit replaces a hit of the same pad at the same tick.

import type { Pattern, PatternHit } from '../../bridge/messages';
import type { EditorRow } from './gridModel';
import { cellWidth } from './layout';

export function hitKey(hit: { tick: number; note: number }): string {
  return `${String(hit.tick)}:${String(hit.note)}`;
}

/** The hits in the rows from rowFrom to rowTo (inclusive) and ticks from tickFrom to tickTo
    (exclusive), in either order. */
export function hitsInRect(
  pattern: Pattern,
  rows: readonly EditorRow[],
  rect: { rowFrom: number; rowTo: number; tickFrom: number; tickTo: number },
): string[] {
  const rowLow = Math.min(rect.rowFrom, rect.rowTo);
  const rowHigh = Math.max(rect.rowFrom, rect.rowTo);
  const tickLow = Math.min(rect.tickFrom, rect.tickTo);
  const tickHigh = Math.max(rect.tickFrom, rect.tickTo);
  const notes = new Set(rows.slice(rowLow, rowHigh + 1).map((row) => row.note));
  return pattern.hits
    .filter((hit) => notes.has(hit.note) && hit.tick >= tickLow && hit.tick < tickHigh)
    .map(hitKey);
}

export function allHits(pattern: Pattern): string[] {
  return pattern.hits.map(hitKey);
}

/** A drag distance in ticks: whole grid steps, or single ticks with Alt (fine). */
export function dragTicks(dx: number, stepTicks: number, fine: boolean): number {
  const steps = dx / cellWidth;
  return fine ? Math.round(steps * stepTicks) : Math.round(steps) * stepTicks;
}

/** Moves the selected hits by ticks and rows, as far as the pattern and the rows allow. A moved
    hit replaces a hit of the same pad at the same tick. Returns the new keys of the moved hits. */
export function moveHits(
  pattern: Pattern,
  keys: readonly string[],
  rows: readonly EditorRow[],
  deltaTicks: number,
  deltaRows: number,
): { pattern: Pattern; keys: string[] } {
  const selected = new Set(keys);
  const moving = pattern.hits.filter((hit) => selected.has(hitKey(hit)));
  if (moving.length === 0) return { pattern, keys: [] };

  const rowOf = (note: number) => rows.findIndex((row) => row.note === note);
  const rowIndexes = moving.map((hit) => rowOf(hit.note));
  if (rowIndexes.includes(-1)) return { pattern, keys: [...keys] };
  const ticks = Math.min(
    Math.max(deltaTicks, -Math.min(...moving.map((hit) => hit.tick))),
    pattern.lengthInTicks - 1 - Math.max(...moving.map((hit) => hit.tick)),
  );
  const rowShift = Math.min(
    Math.max(deltaRows, -Math.min(...rowIndexes)),
    rows.length - 1 - Math.max(...rowIndexes),
  );
  if (ticks === 0 && rowShift === 0) return { pattern, keys: moving.map(hitKey) };

  const moved: PatternHit[] = moving.map((hit, index) => ({
    ...hit,
    tick: hit.tick + ticks,
    note: rows[(rowIndexes[index] ?? 0) + rowShift]?.note ?? hit.note,
  }));
  const movedKeys = new Set(moved.map(hitKey));
  const staying = pattern.hits.filter(
    (hit) => !selected.has(hitKey(hit)) && !movedKeys.has(hitKey(hit)),
  );
  const hits = [...staying, ...moved].sort((a, b) => a.tick - b.tick);
  return { pattern: { ...pattern, hits }, keys: moved.map(hitKey) };
}

export function removeHits(pattern: Pattern, keys: readonly string[]): Pattern {
  const selected = new Set(keys);
  const hits = pattern.hits.filter((hit) => !selected.has(hitKey(hit)));
  return hits.length === pattern.hits.length ? pattern : { ...pattern, hits };
}
