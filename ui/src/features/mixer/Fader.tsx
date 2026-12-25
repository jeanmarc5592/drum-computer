import { useRef, type KeyboardEvent, type PointerEvent } from 'react';
import { mixerLimits } from '../../bridge/messages';
import { cn } from '../../lib/cn';
import { clampDb, faderDb, faderPosition, formatDb } from './mixerModel';

interface FaderProps {
  /** The slider's accessible name, such as "Kick level". */
  label: string;
  gainDb: number;
  onChange: (gainDb: number) => void;
  /** The master's cap carries an accent line. */
  accent?: boolean;
  className?: string;
}

const STEP_DB = 0.5;
const BIG_STEP_DB = 6;
const FINE_DRAG_FACTOR = 0.1;
/** Room above and below the travel, so the cap stays inside the track at both ends. */
const CAP_INSET_PERCENT = 4;

/** A vertical fader in the hardware look (docs/BRAND.md). Drag the cap (Shift for fine moves), use
    the arrow keys (0.5 dB), Page Up/Down (6 dB), Home (+6 dB) or End (silent); double-click resets
    it to 0 dB. */
export function Fader({ label, gainDb, onChange, accent = false, className }: FaderProps) {
  const trackRef = useRef<HTMLDivElement>(null);
  const drag = useRef<{ pointerId: number; lastY: number; position: number } | null>(null);

  const change = (next: number) => {
    const clamped = clampDb(Math.round(next * 10) / 10);
    if (clamped !== gainDb) onChange(clamped);
  };

  const handleKeyDown = (event: KeyboardEvent<HTMLDivElement>) => {
    const fromSilence = gainDb <= mixerLimits.minDb;
    const targets: Record<string, number> = {
      ArrowUp: fromSilence ? -60 : gainDb + STEP_DB,
      ArrowRight: fromSilence ? -60 : gainDb + STEP_DB,
      ArrowDown: gainDb - STEP_DB,
      ArrowLeft: gainDb - STEP_DB,
      PageUp: fromSilence ? -60 : gainDb + BIG_STEP_DB,
      PageDown: gainDb - BIG_STEP_DB,
      Home: mixerLimits.maxDb,
      End: mixerLimits.minDb,
    };
    const target = targets[event.key];
    if (target === undefined) return;
    event.preventDefault();
    // Below −60 dB the next step down silences the channel.
    change(target < -60 && target < gainDb ? mixerLimits.minDb : target);
  };

  const handlePointerDown = (event: PointerEvent<HTMLDivElement>) => {
    if (event.button !== 0) return;
    event.currentTarget.setPointerCapture(event.pointerId);
    drag.current = {
      pointerId: event.pointerId,
      lastY: event.clientY,
      position: faderPosition(gainDb),
    };
  };

  const handlePointerMove = (event: PointerEvent<HTMLDivElement>) => {
    const current = drag.current;
    if (current?.pointerId !== event.pointerId) return;
    const height = trackRef.current?.getBoundingClientRect().height ?? 0;
    if (height <= 0) return;
    const travel = height * (1 - (2 * CAP_INSET_PERCENT) / 100);
    const factor = event.shiftKey ? FINE_DRAG_FACTOR : 1;
    current.position = Math.min(
      1,
      Math.max(0, current.position + ((current.lastY - event.clientY) / travel) * factor),
    );
    current.lastY = event.clientY;
    change(faderDb(current.position));
  };

  const endDrag = (event: PointerEvent<HTMLDivElement>) => {
    if (drag.current?.pointerId !== event.pointerId) return;
    drag.current = null;
    event.currentTarget.releasePointerCapture(event.pointerId);
  };

  const position = faderPosition(gainDb);
  const top = CAP_INSET_PERCENT + (1 - position) * (100 - 2 * CAP_INSET_PERCENT);
  const zeroTop = CAP_INSET_PERCENT + (1 - faderPosition(0)) * (100 - 2 * CAP_INSET_PERCENT);

  return (
    <div
      ref={trackRef}
      role="slider"
      tabIndex={0}
      aria-label={label}
      aria-orientation="vertical"
      aria-valuemin={mixerLimits.minDb}
      aria-valuemax={mixerLimits.maxDb}
      aria-valuenow={gainDb}
      aria-valuetext={formatDb(gainDb)}
      onKeyDown={handleKeyDown}
      onPointerDown={handlePointerDown}
      onPointerMove={handlePointerMove}
      onPointerUp={endDrag}
      onPointerCancel={endDrag}
      onDoubleClick={() => {
        change(0);
      }}
      className={cn(
        'relative flex w-7 cursor-ns-resize touch-none justify-center rounded-sm select-none focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-accent',
        className,
      )}
    >
      <div className="h-full w-1 rounded-full bg-[#070708] shadow-[inset_0_0_0_1px_var(--color-hardware-line)]" />
      <div
        aria-hidden="true"
        className="absolute inset-x-1 h-px bg-[#4a4a52]"
        style={{ top: `${String(zeroTop)}%` }}
      />
      <div
        aria-hidden="true"
        className="absolute left-0 -mt-2 flex h-4 w-7 items-center justify-center rounded-[4px] border border-[#4a4a52] bg-linear-to-b from-[#3a3a42] to-[#25252a] shadow-[0_2px_4px_#000]"
        style={{ top: `${String(top)}%` }}
      >
        <div className={cn('h-0.5 w-[18px]', accent ? 'bg-accent' : 'bg-ink')} />
      </div>
    </div>
  );
}
