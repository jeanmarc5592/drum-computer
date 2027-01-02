import type { Pattern } from '../../bridge/messages';
import { gridLines } from './gridModel';
import { xOfTick, type StepRange } from './layout';

interface GridLinesProps {
  pattern: Pattern;
  stepTicks: number;
  range: StepRange;
  height: number;
}

/** The bar and beat lines of the grid and the velocity lane, inside their SVG. They lie in the
    2px gap between the cells: a bar line fills it, a beat line takes the half next to its beat.
    Centred in the gap, a 1px line would fall between two pixels on a screen without Retina and
    lose half of its contrast. */
export function GridLines({ pattern, stepTicks, range, height }: GridLinesProps) {
  return (
    <g aria-hidden="true" className="pointer-events-none">
      {gridLines(pattern, range.first * stepTicks, range.end * stepTicks).map(({ tick, bar }) => {
        const x = xOfTick(tick, stepTicks) + (bar ? 0 : 0.5);
        return (
          <line
            key={tick}
            data-testid={bar ? 'bar-line' : 'beat-line'}
            x1={x}
            x2={x}
            y1={0}
            y2={height}
            className={bar ? 'stroke-ink-faint stroke-2' : 'stroke-grid-beat'}
          />
        );
      })}
    </g>
  );
}
