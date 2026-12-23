import type { Pattern } from '../../bridge/messages';
import { barCount, ticksPerBar } from './gridModel';
import { cellWidth } from './layout';

interface BarRulerProps {
  pattern: Pattern;
  stepTicks: number;
  height: number;
}

/** Bar numbers above the grid, scrolling with it. */
export function BarRuler({ pattern, stepTicks, height }: BarRulerProps) {
  const barWidth = (ticksPerBar(pattern.timeSignature) / stepTicks) * cellWidth;
  const bars = Array.from({ length: barCount(pattern) }, (_, index) => index + 1);

  return (
    <div
      aria-hidden="true"
      className="relative font-mono text-[10px] text-ink-soft"
      style={{ height, width: (pattern.lengthInTicks / stepTicks) * cellWidth }}
    >
      {bars.map((bar) => (
        <span key={bar} className="absolute top-0 pl-0.5" style={{ left: (bar - 1) * barWidth }}>
          {bar}
        </span>
      ))}
    </div>
  );
}
