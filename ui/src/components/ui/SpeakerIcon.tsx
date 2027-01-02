import { cn } from '../../lib/cn';

/** A speaker with sound waves, for buttons that let the user listen to something. It takes the
    text colour of its button; the button carries the accessible name. */
export function SpeakerIcon({ className }: { className?: string }) {
  return (
    <svg
      viewBox="0 0 16 16"
      aria-hidden="true"
      data-testid="speaker-icon"
      className={cn('size-4', className)}
    >
      <path d="M1.5 6 H4 L8 2.5 V13.5 L4 10 H1.5 Z" className="fill-current" />
      <path
        d="M10.5 5.75 A3.2 3.2 0 0 1 10.5 10.25 M12.4 3.6 A6.2 6.2 0 0 1 12.4 12.4"
        fill="none"
        strokeWidth={1.4}
        strokeLinecap="round"
        className="stroke-current"
      />
    </svg>
  );
}
