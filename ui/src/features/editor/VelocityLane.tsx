import type { KeyboardEvent, PointerEvent } from 'react';
import type { Pattern } from '../../bridge/messages';
import { GridLines } from './GridLines';
import { ticksPerBar, type EditorRow } from './gridModel';
import {
  cellWidth,
  gridWidth,
  laneHeight,
  velocityFromPosition,
  xOfTick,
  type StepRange,
} from './layout';

interface VelocityLaneProps {
  pattern: Pattern;
  row: EditorRow;
  stepTicks: number;
  range: StepRange;
  /** group: the same for every change of one drag, so it undoes in one step. */
  onVelocity: (hitIndex: number, velocity: number, group?: string) => void;
}

const barWidth = 8;

// Counts drags across all lanes, so each drag gets its own undo group.
let dragCount = 0;

/** Velocity bars of the selected row's hits. Drag a bar up or down, or focus it and use the
    arrow keys (Shift for steps of 10). */
export function VelocityLane({ pattern, row, stepTicks, range, onVelocity }: VelocityLaneProps) {
  const width = gridWidth(pattern.lengthInTicks, stepTicks);
  const firstTick = range.first * stepTicks;
  const endTick = range.end * stepTicks;
  const barTicks = ticksPerBar(pattern.timeSignature);

  const setFromPointer = (event: PointerEvent<SVGRectElement>, index: number) => {
    const lane = event.currentTarget.ownerSVGElement?.getBoundingClientRect();
    if (lane === undefined) return;
    const velocity = velocityFromPosition(event.clientY, lane.top, lane.height);
    onVelocity(index, velocity, `velocity drag ${String(dragCount)}`);
  };

  const handleKeyDown = (event: KeyboardEvent<SVGRectElement>, index: number, velocity: number) => {
    const step = event.shiftKey ? 10 : 1;
    const deltas: Record<string, number> = {
      ArrowUp: step,
      ArrowRight: step,
      ArrowDown: -step,
      ArrowLeft: -step,
    };
    const delta = deltas[event.key];
    if (delta === undefined) return;
    event.preventDefault();
    onVelocity(index, velocity + delta);
  };

  return (
    <svg
      role="group"
      aria-label={`Velocity of ${row.name}`}
      width={width}
      height={laneHeight}
      className="block border-t border-line"
    >
      <GridLines pattern={pattern} stepTicks={stepTicks} range={range} height={laneHeight} />
      {pattern.hits.map((hit, index) => {
        if (hit.note !== row.note || hit.tick < firstTick || hit.tick >= endTick) return null;
        const barHeight = (hit.velocity / 127) * (laneHeight - 12);
        const bar = Math.floor(hit.tick / barTicks) + 1;
        const step = Math.floor((hit.tick % barTicks) / stepTicks) + 1;
        const pointerHandlers = {
          onPointerDown: (event: PointerEvent<SVGRectElement>) => {
            event.currentTarget.setPointerCapture(event.pointerId);
            dragCount += 1;
            setFromPointer(event, index);
          },
          onPointerMove: (event: PointerEvent<SVGRectElement>) => {
            if (event.currentTarget.hasPointerCapture(event.pointerId))
              setFromPointer(event, index);
          },
        };
        const x = xOfTick(hit.tick, stepTicks);
        return (
          // Hits have no identity of their own; their index is stable between edits.
          <g key={index}>
            {/* The whole column grabs the bar, so quiet hits are easy to raise. */}
            <rect
              aria-hidden="true"
              x={x}
              y={0}
              width={cellWidth}
              height={laneHeight}
              className="cursor-ns-resize fill-transparent"
              {...pointerHandlers}
            />
            <rect
              role="slider"
              tabIndex={0}
              aria-label={`${row.name} velocity, bar ${String(bar)}, step ${String(step)}`}
              aria-valuemin={1}
              aria-valuemax={127}
              aria-valuenow={hit.velocity}
              x={x + (cellWidth - barWidth) / 2}
              y={laneHeight - barHeight}
              width={barWidth}
              height={barHeight}
              rx={2}
              opacity={0.4 + (0.6 * hit.velocity) / 127}
              onKeyDown={(event) => {
                handleKeyDown(event, index, hit.velocity);
              }}
              className="cursor-ns-resize fill-accent focus-visible:outline-2 focus-visible:outline-ink"
              {...pointerHandlers}
            />
          </g>
        );
      })}
    </svg>
  );
}
