import { useId, useRef, useState, type KeyboardEvent, type PointerEvent } from 'react';
import { transportLimits } from '../../bridge/messages';
import { cn } from '../../lib/cn';
import { LedLabel } from './LedLabel';

interface TempoFieldProps {
  /** The confirmed tempo, as the engine reports it. */
  bpm: number;
  onChange: (bpm: number) => void;
  /** Called with the reason when a typed tempo is rejected. */
  onInvalid: (message: string) => void;
  className?: string;
}

const PIXELS_PER_BPM = 4;
/** Pointer travel below this is a click, not a drag. */
const DRAG_THRESHOLD_PIXELS = 3;

export const tempoRangeMessage = `The tempo must be between ${String(transportLimits.minBpm)} and ${String(transportLimits.maxBpm)} BPM`;

function roundToTenth(bpm: number): number {
  return Math.round(bpm * 10) / 10;
}

function clampBpm(bpm: number): number {
  return Math.min(transportLimits.maxBpm, Math.max(transportLimits.minBpm, roundToTenth(bpm)));
}

/** The tempo digits of the LED display, a text field with the spinbutton role (a number input
    would show a decimal comma in some locales). Click to type a tempo (Enter or leaving the field takes
    it, Escape drops it), drag vertically, or use the arrow keys (Shift: tenths) and Page Up/Down.
    While it is being changed, and until it loses the focus, it shows its own value, so it does not
    jump back or lose steps before the engine has confirmed a change. */
export function TempoField({ bpm, onChange, onInvalid, className }: TempoFieldProps) {
  const inputId = useId();
  const inputRef = useRef<HTMLInputElement>(null);
  const [draft, setDraft] = useState<string | null>(null);
  const [pending, setPending] = useState<number | null>(null);
  const drag = useRef<{
    pointerId: number;
    startY: number;
    startBpm: number;
    moved: boolean;
  } | null>(null);

  const shown = pending ?? bpm;

  const send = (next: number) => {
    const clamped = clampBpm(next);
    setDraft(null);
    setPending(clamped);
    if (clamped !== shown) onChange(clamped);
  };

  const release = () => {
    setPending(null);
  };

  const commitDraft = () => {
    if (draft === null) return;
    // A decimal comma, as typed with a German keyboard, counts as a point.
    const typed = Number(draft.replace(',', '.'));
    setDraft(null);

    if (
      draft.trim() === '' ||
      !(typed >= transportLimits.minBpm && typed <= transportLimits.maxBpm)
    ) {
      onInvalid(tempoRangeMessage);
      return;
    }

    const next = roundToTenth(typed);
    if (next !== bpm) onChange(next);
  };

  const handleKeyDown = (event: KeyboardEvent<HTMLInputElement>) => {
    if (event.key === 'Enter') {
      commitDraft();
      return;
    }
    if (event.key === 'Escape') {
      setDraft(null);
      return;
    }

    const fine = event.shiftKey ? 0.1 : 1;
    const steps: Record<string, number> = {
      ArrowUp: fine,
      ArrowDown: -fine,
      PageUp: 10,
      PageDown: -10,
    };
    const step = steps[event.key];
    if (step === undefined) return;
    event.preventDefault();
    send(shown + step);
  };

  const handlePointerDown = (event: PointerEvent<HTMLInputElement>) => {
    if (event.button !== 0 || document.activeElement === event.currentTarget) return;
    event.currentTarget.setPointerCapture(event.pointerId);
    drag.current = {
      pointerId: event.pointerId,
      startY: event.clientY,
      startBpm: shown,
      moved: false,
    };
  };

  const handlePointerMove = (event: PointerEvent<HTMLInputElement>) => {
    const current = drag.current;
    if (current?.pointerId !== event.pointerId) return;
    const travel = current.startY - event.clientY;
    if (!current.moved && Math.abs(travel) < DRAG_THRESHOLD_PIXELS) return;
    current.moved = true;
    send(current.startBpm + Math.round(travel / PIXELS_PER_BPM));
  };

  const handlePointerUp = (event: PointerEvent<HTMLInputElement>) => {
    const current = drag.current;
    if (current?.pointerId !== event.pointerId) return;
    drag.current = null;
    event.currentTarget.releasePointerCapture(event.pointerId);
    release();

    if (!current.moved) {
      inputRef.current?.focus();
      inputRef.current?.select();
    }
  };

  return (
    <div className={cn('flex flex-col', className)}>
      <LedLabel htmlFor={inputId}>Tempo</LedLabel>
      <input
        ref={inputRef}
        id={inputId}
        type="text"
        role="spinbutton"
        inputMode="decimal"
        autoComplete="off"
        spellCheck={false}
        aria-valuemin={transportLimits.minBpm}
        aria-valuemax={transportLimits.maxBpm}
        aria-valuenow={shown}
        aria-valuetext={`${shown.toFixed(1)} BPM`}
        value={draft ?? shown.toFixed(1)}
        onChange={(event) => {
          setDraft(event.target.value);
        }}
        onKeyDown={handleKeyDown}
        onBlur={() => {
          commitDraft();
          release();
        }}
        onPointerDown={handlePointerDown}
        onPointerMove={handlePointerMove}
        onPointerUp={handlePointerUp}
        onPointerCancel={handlePointerUp}
        onMouseDown={(event) => {
          // A press on the unfocused digits may become a drag: focus comes on release instead.
          if (document.activeElement !== event.currentTarget) event.preventDefault();
        }}
        className={
          'w-[5.5ch] cursor-ns-resize rounded-sm bg-transparent font-mono text-[30px] leading-none font-bold text-led text-shadow-led focus:cursor-text focus:outline-2 focus:outline-offset-2 focus:outline-accent'
        }
      />
    </div>
  );
}
