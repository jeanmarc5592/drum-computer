import type { KeyboardEvent, MouseEvent, PointerEvent } from 'react';
import { triggerPad } from '../../bridge/engine';
import { cn } from '../../lib/cn';
import { useAppStore } from '../../store/appStore';
import type { GmPad } from './gmPads';
import { keyboardVelocity, velocityFromPosition } from './velocity';

interface PadProps {
  pad: GmPad;
  enabled: boolean;
}

/** A pad lights up with each hit, brighter for louder hits; it switches off with a short fade,
    or at once when the user asks for reduced motion (index.css). */
export function Pad({ pad, enabled }: PadProps) {
  const light = useAppStore((state) => state.padLights[pad.note]);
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
        'relative flex aspect-square flex-col items-start justify-end rounded-lg border border-line-strong p-[7px] text-left select-none',
        'bg-linear-to-b from-raised-from to-raised-to shadow-raised transition-colors',
        'active:border-accent active:from-pressed-from active:to-pressed-to active:shadow-glow',
        'focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-accent',
        'disabled:text-ink-faint disabled:opacity-50 disabled:shadow-none',
      )}
    >
      <span
        aria-hidden="true"
        data-testid="pad-light"
        data-lit={light === undefined ? undefined : 'true'}
        className="pointer-events-none absolute inset-0 rounded-lg bg-accent transition-opacity ease-out"
        style={{
          opacity: light === undefined ? 0 : 0.15 + (0.55 * light) / 127,
          transitionDuration: light === undefined ? '90ms' : '0ms',
        }}
      />
      <span className="relative text-[11px] leading-tight font-semibold">{pad.name}</span>
      <span className="relative font-mono text-[10px] text-ink-faint" aria-hidden="true">
        {pad.note}
      </span>
    </button>
  );
}
