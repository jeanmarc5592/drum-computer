import type { ReactNode } from 'react';
import { Button } from '../../components/ui/Button';
import { cn } from '../../lib/cn';

interface TransportButtonProps {
  /** Accessible name, such as "Metronome" for the CLICK button. */
  label: string;
  /** A toggle shows its state with aria-pressed and a status LED; leave undefined for a plain button. */
  pressed?: boolean;
  /** Short text under the LED. */
  caption?: string;
  /** An icon instead of LED and caption, for Play and Stop. */
  icon?: ReactNode;
  onClick: () => void;
}

/** A raised 52px button of the top bar (docs/BRAND.md). */
export function TransportButton({ label, pressed, caption, icon, onClick }: TransportButtonProps) {
  return (
    <Button
      variant="hardware"
      aria-label={label}
      aria-pressed={pressed}
      onClick={onClick}
      className="size-[52px] flex-col gap-1 rounded-lg p-0 text-[10px] leading-[1.1] font-normal tracking-[0.1em] uppercase"
    >
      {icon ?? (
        <>
          <span
            aria-hidden="true"
            className={cn(
              'size-1.5 rounded-full',
              pressed === true ? 'bg-accent shadow-led' : 'bg-led-off',
            )}
          />
          <span aria-hidden="true" className="max-w-11 text-center whitespace-normal">
            {caption}
          </span>
        </>
      )}
    </Button>
  );
}
