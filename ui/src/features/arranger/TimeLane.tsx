import { timeLaneHeight } from './layout';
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
      style={{ height: timeLaneHeight, width: totalBars * zoom }}
    >
      {meterChanges(song).map((change) => (
        <span
          key={change.bar}
          className="absolute top-0 flex h-full items-center pl-2 shadow-[inset_1px_0_0_var(--color-line-strong)]"
          style={{ left: change.bar * zoom }}
        >
          {`${String(change.timeSignature.numerator)}/${String(change.timeSignature.denominator)}`}
        </span>
      ))}
    </div>
  );
}
