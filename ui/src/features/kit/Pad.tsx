import type { KeyboardEvent, MouseEvent, PointerEvent } from 'react';
import { triggerPad } from '../../bridge/engine';
import { cn } from '../../lib/cn';
import type { GmPad } from './gmPads';
import { keyboardVelocity, velocityFromPosition } from './velocity';

interface PadProps {
  pad: GmPad;
  enabled: boolean;
}

export function Pad({ pad, enabled }: PadProps) {
  // Pointer hits play on press, for the shortest delay and a velocity from the position.
  const handlePointerDown = (event: PointerEvent<HTMLButtonElement>) => {
    // Pointer events can reach disabled buttons, so check here as well.
    if (!enabled || event.button !== 0) return;
    const rect = event.currentTarget.getBoundingClientRect();
    void triggerPad(pad.note, velocityFromPosition(event.clientY, rect));
  };

  // Space belongs to the transport (Play/Stop), so it must not activate the pad.
  const handleKeyDown = (event: KeyboardEvent<HTMLButtonElement>) => {
    if (event.key === ' ') event.preventDefault();
  };

  // A click without a pointer press (detail 0) comes from the keyboard: Enter.
  const handleClick = (event: MouseEvent<HTMLButtonElement>) => {
    if (event.detail === 0) void triggerPad(pad.note, keyboardVelocity);
  };

  return (
    <button
      type="button"
      disabled={!enabled}
      onPointerDown={handlePointerDown}
      onKeyDown={handleKeyDown}
      onClick={handleClick}
      className={cn(
        'flex aspect-square flex-col items-start justify-end rounded-lg border border-line-strong p-[7px] text-left select-none',
        'bg-linear-to-b from-raised-from to-raised-to shadow-raised transition-colors',
        'active:border-accent active:from-pressed-from active:to-pressed-to active:shadow-glow',
        'focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-accent',
        'disabled:text-ink-faint disabled:opacity-50 disabled:shadow-none',
      )}
    >
      <span className="text-[11px] leading-tight font-semibold">{pad.name}</span>
      <span className="font-mono text-[10px] text-ink-faint" aria-hidden="true">
        {pad.note}
      </span>
    </button>
  );
}
