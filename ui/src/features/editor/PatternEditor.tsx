import { useRef, useState, type UIEvent } from 'react';
import { editPattern, redoPattern, undoPattern } from '../../bridge/engine';
import { useAppStore } from '../../store/appStore';
import { padDisplayName } from '../kit/padNames';
import { EditorHeader } from './EditorHeader';
import { adjustVelocity, editorRows, setHitVelocity, stepCount, toggleCell } from './gridModel';
import { cellWidth, laneHeight, rowHeight, visibleSteps } from './layout';
import { BarRuler } from './BarRuler';
import { PatternGrid, type Cell } from './PatternGrid';
import { useHitEditing } from './useHitEditing';
import { useUndoShortcuts } from './useUndoShortcuts';
import { VelocityLane } from './VelocityLane';

const labelWidth = 'w-24';
const rulerHeight = 18;

export function PatternEditor() {
  const pattern = useAppStore((state) => state.pattern);
  const stepTicks = useAppStore((state) => state.resolutionTicks);
  const playhead = useAppStore((state) => state.playhead);
  // During a library preview another groove plays, so the editor shows no playhead.
  const previewing = useAppStore((state) => state.previewId !== '');
  const availableNotes = useAppStore((state) => state.kit.availableNotes);
  const syncError = useAppStore((state) => state.patternSyncError);
  const padNames = useAppStore((state) => state.padNames);
  const padSamples = useAppStore((state) => state.kit.padSamples);
  const [cursor, setCursor] = useState<Cell>({ row: 0, step: 0 });
  const [scroll, setScroll] = useState({ left: 0, width: 0 });
  const scroller = useRef<HTMLDivElement>(null);

  useUndoShortcuts(undoPattern, redoPattern);

  const rows = editorRows(pattern?.hits ?? [], (pad) => padDisplayName(pad, padNames, padSamples));
  const steps = pattern === null ? 0 : stepCount(pattern, stepTicks);
  // The cursor stays inside the grid when rows, the resolution or the length change.
  const safeCursor = {
    row: Math.min(cursor.row, rows.length - 1),
    step: Math.min(cursor.step, Math.max(0, steps - 1)),
  };
  const selectedRow = rows[safeCursor.row] ?? rows[0];
  const hitEditing = useHitEditing({
    pattern: pattern ?? {
      name: '',
      hits: [],
      lengthInTicks: 0,
      timeSignature: { numerator: 4, denominator: 4 },
    },
    rows,
    stepTicks,
    steps,
    cursor: safeCursor,
    moveCursor: (cell) => {
      moveCursor(cell);
    },
  });
  const range = visibleSteps(scroll.left, scroll.width, steps);

  const handleScroll = (event: UIEvent<HTMLDivElement>) => {
    setScroll({ left: event.currentTarget.scrollLeft, width: event.currentTarget.clientWidth });
  };

  const moveCursor = (cell: Cell) => {
    setCursor(cell);
    // Keep the cursor cell in view while moving with the keyboard.
    const container = scroller.current;
    if (container === null) return;
    const x = cell.step * cellWidth;
    if (x < container.scrollLeft) container.scrollLeft = x;
    else if (
      x + cellWidth > container.scrollLeft + container.clientWidth &&
      container.clientWidth > 0
    )
      container.scrollLeft = x + cellWidth - container.clientWidth;
  };

  return (
    <section aria-label="Pattern editor" className="flex min-h-full flex-col">
      <EditorHeader />

      <div className="flex flex-1 flex-col gap-3 px-5 py-3.5">
        {pattern === null || selectedRow === undefined ? (
          <p className="text-ink-muted">Load a groove or start a new pattern to edit it here.</p>
        ) : (
          <div className="flex">
            <div className={`${labelWidth} shrink-0 text-xs`} aria-hidden="true">
              <div style={{ height: rulerHeight }} />
              {rows.map((row, index) => (
                <div
                  key={row.note}
                  style={{ height: rowHeight }}
                  className={
                    index === safeCursor.row
                      ? 'flex items-center font-semibold text-ink'
                      : 'flex items-center text-ink-muted'
                  }
                >
                  {row.name}
                </div>
              ))}
              <div
                style={{ height: laneHeight }}
                className="flex items-start border-t border-line pt-2 text-[11px] text-ink-muted"
              >
                Velocity: {selectedRow.name}
              </div>
            </div>

            <div ref={scroller} className="min-w-0 flex-1 overflow-x-auto" onScroll={handleScroll}>
              <BarRuler pattern={pattern} stepTicks={stepTicks} height={rulerHeight} />
              <PatternGrid
                pattern={pattern}
                rows={rows}
                stepTicks={stepTicks}
                range={range}
                cursor={safeCursor}
                playhead={previewing ? { ...playhead, playing: false } : playhead}
                availableNotes={availableNotes}
                onToggle={(cell) => {
                  const row = rows[cell.row];
                  if (row !== undefined)
                    editPattern((current) => toggleCell(current, row.note, cell.step, stepTicks));
                }}
                onCursorMove={moveCursor}
                selection={hitEditing.selection}
                marquee={hitEditing.marquee}
                onCellPointerDown={hitEditing.onCellPointerDown}
                onKeyDown={hitEditing.onKeyDown}
                onVelocityStep={(cell, delta) => {
                  const row = rows[cell.row];
                  if (row !== undefined)
                    editPattern((current) =>
                      adjustVelocity(current, row.note, cell.step, stepTicks, delta),
                    );
                }}
              />
              <VelocityLane
                pattern={pattern}
                row={selectedRow}
                stepTicks={stepTicks}
                range={range}
                onVelocity={(index, velocity, group) => {
                  editPattern(
                    (current) => setHitVelocity(current, index, velocity),
                    group === undefined ? undefined : { group },
                  );
                }}
              />
            </div>
          </div>
        )}

        {syncError !== null && (
          <p role="alert" className="text-danger">
            {syncError}
          </p>
        )}

        <p className="mt-auto text-[11px] text-ink-faint">
          Click a cell or press Enter to add or remove a hit. Drag hits to move them (Alt for single
          ticks), drag on an empty spot to select. Arrow keys move the cursor, Shift+arrows select,
          Cmd/Ctrl+arrows move the selection, Alt+Up/Down changes the velocity, Cmd/Ctrl+Z undoes.
        </p>
      </div>
    </section>
  );
}
