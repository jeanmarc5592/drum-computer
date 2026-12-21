import type { KeyboardEvent } from 'react';
import type { Pattern, Playhead } from '../../bridge/messages';
import { cn } from '../../lib/cn';
import {
  barCount,
  cellRange,
  hitsInCell,
  stepCount,
  ticksPerBar,
  type EditorRow,
} from './gridModel';
import { cellWidth, rowHeight, type StepRange } from './layout';

export interface Cell {
  row: number;
  step: number;
}

interface PatternGridProps {
  pattern: Pattern;
  rows: EditorRow[];
  stepTicks: number;
  range: StepRange;
  cursor: Cell;
  playhead: Playhead;
  /** Notes the kit has a sound for; empty when no kit is loaded (then nothing is dimmed). */
  availableNotes: number[];
  onToggle: (cell: Cell) => void;
  onCursorMove: (cell: Cell) => void;
  onVelocityStep: (cell: Cell, delta: number) => void;
}

const velocityStep = 10;

function cellId(cell: Cell): string {
  return `pattern-cell-${String(cell.row)}-${String(cell.step)}`;
}

function cellLabel(row: EditorRow, step: number, stepsPerBar: number): string {
  const bar = Math.floor(step / stepsPerBar) + 1;
  return `${row.name}, bar ${String(bar)}, step ${String((step % stepsPerBar) + 1)}`;
}

/** The drum grid: one SVG row per instrument, cells at the grid resolution, hits drawn where
    they really are (off-grid ones within their cell), brighter for higher velocities. */
export function PatternGrid({
  pattern,
  rows,
  stepTicks,
  range,
  cursor,
  playhead,
  availableNotes,
  onToggle,
  onCursorMove,
  onVelocityStep,
}: PatternGridProps) {
  const steps = stepCount(pattern, stepTicks);
  const barTicks = ticksPerBar(pattern.timeSignature);
  const beatTicks = (4 * 960) / pattern.timeSignature.denominator;
  const stepsPerBar = Math.ceil(barTicks / stepTicks);
  const width = (pattern.lengthInTicks / stepTicks) * cellWidth;
  const height = rows.length * rowHeight;
  const xOf = (tick: number) => (tick / stepTicks) * cellWidth;
  const visibleSteps = Array.from(
    { length: range.end - range.first },
    (_, index) => range.first + index,
  );
  const firstTick = range.first * stepTicks;
  const endTick = range.end * stepTicks;

  const handleKeyDown = (event: KeyboardEvent<SVGSVGElement>) => {
    const moves: Record<string, Cell> = {
      ArrowLeft: { row: cursor.row, step: Math.max(0, cursor.step - 1) },
      ArrowRight: { row: cursor.row, step: Math.min(steps - 1, cursor.step + 1) },
      ArrowUp: { row: Math.max(0, cursor.row - 1), step: cursor.step },
      ArrowDown: { row: Math.min(rows.length - 1, cursor.row + 1), step: cursor.step },
    };

    if (event.altKey && (event.key === 'ArrowUp' || event.key === 'ArrowDown')) {
      event.preventDefault();
      onVelocityStep(cursor, event.key === 'ArrowUp' ? velocityStep : -velocityStep);
      return;
    }

    const move = moves[event.key];
    if (move !== undefined) {
      event.preventDefault();
      onCursorMove(move);
    } else if (event.key === 'Enter') {
      event.preventDefault();
      onToggle(cursor);
    }
  };

  // Beat and bar lines within the rendered range.
  const lines: { x: number; bar: boolean }[] = [];
  for (
    let tick = Math.ceil(firstTick / beatTicks) * beatTicks;
    tick <= endTick;
    tick += beatTicks
  ) {
    if (tick <= pattern.lengthInTicks) lines.push({ x: xOf(tick), bar: tick % barTicks === 0 });
  }

  const showPlayhead = playhead.playing && !playhead.countingIn;

  return (
    <svg
      role="grid"
      aria-label={`Pattern, ${String(barCount(pattern))} bars`}
      aria-activedescendant={cellId(cursor)}
      tabIndex={0}
      width={width}
      height={height}
      onKeyDown={handleKeyDown}
      className="block focus-visible:outline-2 focus-visible:outline-accent"
    >
      {rows.map((row, rowIndex) => {
        const dimmed = availableNotes.length > 0 && !availableNotes.includes(row.note);
        return (
          <g key={row.note} role="row" aria-label={row.name} opacity={dimmed ? 0.45 : 1}>
            {visibleSteps.map((step) => {
              const filled = hitsInCell(pattern, row.note, step, stepTicks).length > 0;
              const { start, end } = cellRange(pattern, step, stepTicks);
              const isCursor = cursor.row === rowIndex && cursor.step === step;
              return (
                <rect
                  key={step}
                  id={cellId({ row: rowIndex, step })}
                  role="gridcell"
                  aria-label={cellLabel(row, step, stepsPerBar)}
                  aria-selected={filled}
                  x={xOf(start) + 1}
                  y={rowIndex * rowHeight + 1}
                  width={xOf(end) - xOf(start) - 2}
                  height={rowHeight - 2}
                  rx={3}
                  onClick={() => {
                    onCursorMove({ row: rowIndex, step });
                    onToggle({ row: rowIndex, step });
                  }}
                  className={cn(
                    'cursor-pointer fill-surface hover:fill-surface-raised',
                    Math.floor(step / stepsPerBar) % 2 === 1 && 'fill-surface/70',
                    isCursor && 'stroke-accent stroke-2',
                  )}
                />
              );
            })}
          </g>
        );
      })}

      {lines.map(({ x, bar }) => (
        <line
          key={x}
          x1={x}
          x2={x}
          y1={0}
          y2={height}
          aria-hidden="true"
          className={cn('pointer-events-none', bar ? 'stroke-ink-muted' : 'stroke-ink-muted/30')}
        />
      ))}

      {pattern.hits.map((hit, index) => {
        if (hit.tick < firstTick || hit.tick >= endTick) return null;
        const rowIndex = rows.findIndex((row) => row.note === hit.note);
        if (rowIndex === -1) return null;
        return (
          <rect
            // Hits have no identity of their own; their index is stable between edits.
            key={index}
            aria-hidden="true"
            x={xOf(hit.tick) + 3}
            y={rowIndex * rowHeight + 5}
            width={Math.max(6, cellWidth - 6)}
            height={rowHeight - 10}
            rx={2}
            opacity={0.35 + (0.65 * hit.velocity) / 127}
            className="pointer-events-none fill-accent"
          />
        );
      })}

      {showPlayhead && (
        <line
          aria-hidden="true"
          x1={xOf(playhead.tick)}
          x2={xOf(playhead.tick)}
          y1={0}
          y2={height}
          className="pointer-events-none stroke-ink stroke-2"
        />
      )}
    </svg>
  );
}
