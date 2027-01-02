import { cn } from '../../lib/cn';
import { isMainBar, laneGrid, timeLaneHeight } from './layout';
import { meterChanges, type Song } from './songModel';

interface TimeLaneProps {
  song: Song;
  zoom: number;
  totalBars: number;
}

/** The time signature, which comes from the clips. */
export function TimeLane({ song, zoom, totalBars }: TimeLaneProps) {
  return (
    <div
      role="group"
      aria-label="Time signature"
      className="relative rounded-md bg-panel font-mono text-[11px] text-ink-soft"
      style={{ height: timeLaneHeight, width: totalBars * zoom, ...laneGrid(zoom) }}
    >
      {meterChanges(song).map((change) => (
        <span
          key={change.bar}
          className={cn(
            'absolute top-0 flex h-full items-center pl-1.5',
            // Marks the bar also at the zooms that show only the main lines.
            !isMainBar(change.bar) && 'shadow-[inset_1px_0_0_var(--color-bar-line)]',
          )}
          style={{ left: change.bar * zoom }}
        >
          {/* The background keeps the bar lines away from the digits. */}
          <span className="bg-panel px-0.5">
            {`${String(change.timeSignature.numerator)}/${String(change.timeSignature.denominator)}`}
          </span>
        </span>
      ))}
    </div>
  );
}
