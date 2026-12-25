import type { KeyboardEvent, MouseEvent, PointerEvent } from 'react';
import { triggerPad } from '../../bridge/engine';
import type { PadSampleState } from '../../bridge/messages';
import { cn } from '../../lib/cn';
import { useAppStore } from '../../store/appStore';
import type { GmPad } from './gmPads';
import { PadSoundMenu } from './PadSoundMenu';
import { keyboardVelocity, velocityFromPosition } from './velocity';

interface PadProps {
  pad: GmPad;
  enabled: boolean;
  /** The sample the user put on this pad, if any (docs/PLAN_M7.md). */
  sample?: PadSampleState | undefined;
  /** The name the pad shows: the user's, the sample's or the GM name. */
  displayName?: string;
  /** The user gave the pad a name of its own. */
  renamed?: boolean;
}

const sampleMarks = {
  ready: { label: 'Own sample', className: 'bg-accent' },
  loading: { label: 'Sample loading', className: 'bg-ink-faint' },
  missing: { label: 'Sample missing', className: 'bg-danger' },
  error: { label: 'Sample failed', className: 'bg-danger' },
} as const;

/** A dot that says the pad plays the user's own sample, or why it does not. */
function SampleMark({ sample }: { sample: PadSampleState }) {
  const mark = sampleMarks[sample.status];
  return (
    <span
      role="img"
      aria-label={mark.label}
      className={cn('inline-block size-1.5 shrink-0 rounded-full', mark.className)}
    />
  );
}

/** A pad lights up with each hit, brighter for louder hits; it switches off with a short fade,
    or at once when the user asks for reduced motion (index.css). */
export function Pad({ pad, enabled, sample, displayName = pad.name, renamed = false }: PadProps) {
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
    <div role="group" aria-label={displayName} className="group relative">
      <button
        type="button"
        disabled={!enabled}
        onPointerDown={handlePointerDown}
        onKeyDown={handleKeyDown}
        onClick={handleClick}
        className={cn(
          'relative flex aspect-square w-full flex-col items-start justify-end rounded-lg border border-line-strong p-[7px] text-left select-none',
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
        <span
          className="relative flex w-full min-w-0 items-center gap-1 text-[11px] leading-tight font-semibold"
          title={sample?.path}
        >
          {sample !== undefined && <SampleMark sample={sample} />}
          <span className="line-clamp-2 break-words">{displayName}</span>
        </span>
        {/* A renamed pad keeps its GM name next to the note, so the kit piece stays clear. */}
        <span
          className="relative w-full truncate font-mono text-[10px] text-ink-faint"
          aria-hidden="true"
        >
          {displayName === pad.name ? pad.note : `${pad.name} · ${String(pad.note)}`}
        </span>
      </button>
      <PadSoundMenu
        pad={pad}
        displayName={displayName}
        renamed={renamed}
        sample={sample}
        prominent={sample !== undefined || !enabled}
      />
    </div>
  );
}
