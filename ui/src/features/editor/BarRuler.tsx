import type { Pattern } from '../../bridge/messages';
import { barCount, ticksPerBar } from './gridModel';
import { gridWidth, xOfTick } from './layout';

interface BarRulerProps {
  pattern: Pattern;
  stepTicks: number;
  height: number;
}

/** Bar numbers above the grid, scrolling with it. */
export function BarRuler({ pattern, stepTicks, height }: BarRulerProps) {
  const barTicks = ticksPerBar(pattern.timeSignature);
  const bars = Array.from({ length: barCount(pattern) }, (_, index) => index + 1);

  return (
    <div
      aria-hidden="true"
      className="relative font-mono text-[10px] text-ink-soft"
      style={{ height, width: gridWidth(pattern.lengthInTicks, stepTicks) }}
    >
      {bars.map((bar) => (
        <span
          key={bar}
          className="absolute top-0 pl-0.5"
          style={{ left: xOfTick((bar - 1) * barTicks, stepTicks) }}
        >
          {bar}
        </span>
      ))}
    </div>
  );
}
