import { useState, type KeyboardEvent, type PointerEvent } from 'react';
import { editPattern } from '../../bridge/engine';
import type { Pattern } from '../../bridge/messages';
import { nextDragGroup, trackDrag } from '../../lib/trackDrag';
import { useAppStore } from '../../store/appStore';
import { hitsInCell, toggleCell, type EditorRow } from './gridModel';
import { allHits, dragTicks, hitKey, hitsInRect, moveHits, removeHits } from './hitSelection';
import { cellWidth, gridEdge, rowHeight } from './layout';
import type { Cell, Marquee } from './PatternGrid';

interface HitEditingOptions {
  pattern: Pattern;
  rows: EditorRow[];
  stepTicks: number;
  steps: number;
  cursor: Cell;
  moveCursor: (cell: Cell) => void;
}

function clamp(value: number, min: number, max: number): number {
  return Math.min(max, Math.max(min, value));
}

/** Selecting and moving hits with the pointer and the keyboard (docs/PLAN_M5.md). */
export function useHitEditing({
  pattern,
  rows,
  stepTicks,
  steps,
  cursor,
  moveCursor,
}: HitEditingOptions) {
  const keys = useAppStore((state) => state.hitSelection);
  const [marquee, setMarquee] = useState<Marquee | null>(null);
  const [anchor, setAnchor] = useState<Cell | null>(null);

  const select = (next: string[]) => {
    useAppStore.getState().hitSelectionChanged(next);
  };

  const keysInCell = (current: Pattern, cell: Cell): string[] => {
    const row = rows[cell.row];
    if (row === undefined) return [];
    return hitsInCell(current, row.note, cell.step, stepTicks).flatMap((index) => {
      const hit = current.hits[index];
      return hit === undefined ? [] : [hitKey(hit)];
    });
  };

  const toggle = (cell: Cell) => {
    const row = rows[cell.row];
    if (row !== undefined)
      editPattern((current) => toggleCell(current, row.note, cell.step, stepTicks));
  };

  /** The cells from one cell to another as a rectangle of rows and ticks. */
  const rectBetween = (from: Cell, to: Cell): Marquee => ({
    rowFrom: from.row,
    rowTo: to.row,
    tickFrom: Math.min(from.step, to.step) * stepTicks,
    tickTo: Math.min(pattern.lengthInTicks, (Math.max(from.step, to.step) + 1) * stepTicks),
  });

  const onCellPointerDown = (event: PointerEvent<SVGRectElement>, cell: Cell) => {
    if (event.button !== 0) return;
    moveCursor(cell);
    setAnchor(null);
    const start = useAppStore.getState().pattern;
    if (start === null) return;
    const current = useAppStore.getState().hitSelection;
    const inCell = keysInCell(start, cell);

    if (inCell.length > 0) {
      // A press on a hit: Shift-click changes the selection, a drag moves it, a click removes.
      if (event.shiftKey) {
        const all = inCell.every((key) => current.includes(key));
        select(all ? current.filter((key) => !inCell.includes(key)) : [...current, ...inCell]);
        return;
      }
      const moving = inCell.some((key) => current.includes(key)) ? current : inCell;
      select(moving);
      const group = nextDragGroup('move-hits');
      const startRows = rows;
      trackDrag(event, {
        move: (dx, dy, move) => {
          const result = moveHits(
            start,
            moving,
            startRows,
            dragTicks(dx, stepTicks, move.altKey),
            Math.round(dy / rowHeight),
          );
          editPattern(() => result.pattern, { group });
          select(result.keys);
        },
        end: (dragged) => {
          if (dragged) return;
          select([]);
          toggle(cell);
        },
      });
      return;
    }

    if (event.shiftKey) return;
    // A press on an empty spot: a drag draws a selection rectangle, a click adds a hit.
    const grid = event.currentTarget.ownerSVGElement ?? event.currentTarget;
    const bounds = grid.getBoundingClientRect();
    trackDrag(event, {
      move: (_dx, _dy, move) => {
        const to = {
          row: clamp(Math.floor((move.clientY - bounds.top) / rowHeight), 0, rows.length - 1),
          step: clamp(
            Math.floor((move.clientX - bounds.left - gridEdge) / cellWidth),
            0,
            steps - 1,
          ),
        };
        const rect = rectBetween(cell, to);
        setMarquee(rect);
        select(hitsInRect(start, rows, rect));
      },
      end: (dragged) => {
        setMarquee(null);
        if (dragged) return;
        select([]);
        toggle(cell);
      },
    });
  };

  const onKeyDown = (event: KeyboardEvent<SVGSVGElement>) => {
    const command = event.metaKey || event.ctrlKey;
    const arrows: Record<string, { step: number; row: number }> = {
      ArrowLeft: { step: -1, row: 0 },
      ArrowRight: { step: 1, row: 0 },
      ArrowUp: { step: 0, row: -1 },
      ArrowDown: { step: 0, row: 1 },
    };
    const arrow = arrows[event.key];

    if (event.key === 'Escape') {
      if (keys.length === 0) return;
      event.preventDefault();
      select([]);
    } else if (event.key === 'Delete' || event.key === 'Backspace') {
      if (keys.length === 0) return;
      event.preventDefault();
      editPattern((current) => removeHits(current, keys));
      select([]);
    } else if (command && event.key.toLowerCase() === 'a') {
      event.preventDefault();
      select(allHits(pattern));
    } else if (arrow !== undefined && command) {
      // Cmd/Ctrl+arrows move the selection, or the hits in the cursor cell.
      event.preventDefault();
      const moving = keys.length > 0 ? keys : keysInCell(pattern, cursor);
      if (moving.length === 0) return;
      const result = moveHits(pattern, moving, rows, arrow.step * stepTicks, arrow.row);
      editPattern(() => result.pattern);
      select(result.keys);
      moveCursor({
        row: clamp(cursor.row + arrow.row, 0, rows.length - 1),
        step: clamp(cursor.step + arrow.step, 0, steps - 1),
      });
    } else if (arrow !== undefined && event.shiftKey && !event.altKey) {
      // Shift+arrows extend a rectangular selection from the cell where it started.
      event.preventDefault();
      const from = anchor ?? cursor;
      const to = {
        row: clamp(cursor.row + arrow.row, 0, rows.length - 1),
        step: clamp(cursor.step + arrow.step, 0, steps - 1),
      };
      setAnchor(from);
      moveCursor(to);
      select(hitsInRect(pattern, rows, rectBetween(from, to)));
    } else if (arrow !== undefined) {
      setAnchor(null);
    }
  };

  return { selection: new Set(keys), marquee, onCellPointerDown, onKeyDown };
}
