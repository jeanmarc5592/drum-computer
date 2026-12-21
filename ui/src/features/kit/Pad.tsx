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
        'flex aspect-square flex-col items-center justify-end gap-1 rounded-lg bg-surface-raised p-3 text-sm font-medium select-none',
        'bg-gradient-to-t from-surface-raised to-accent/25 transition-colors active:to-accent/60',
        'focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-accent',
        'disabled:bg-none disabled:text-ink-muted disabled:opacity-50',
      )}
    >
      <span>{pad.name}</span>
      <span className="text-xs text-ink-muted" aria-hidden="true">
        {pad.note}
      </span>
    </button>
  );
}
