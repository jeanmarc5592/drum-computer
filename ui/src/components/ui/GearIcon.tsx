import { cn } from '../../lib/cn';

/** A cog, for buttons that open settings. It takes the text colour of its button; the button
    carries the accessible name. */
export function GearIcon({ className }: { className?: string }) {
  return (
    <svg viewBox="0 0 16 16" aria-hidden="true" className={cn('size-4', className)}>
      <path
        d="M6.9 3.1 L7 1.1 L9 1.1 L9.1 3.1 L10.6 3.8 L12.2 2.4 L13.6 3.8 L12.2 5.4 L12.9 6.9 L14.9 7 L14.9 9 L12.9 9.1 L12.2 10.6 L13.6 12.2 L12.2 13.6 L10.6 12.2 L9.1 12.9 L9 14.9 L7 14.9 L6.9 12.9 L5.4 12.2 L3.8 13.6 L2.4 12.2 L3.8 10.6 L3.1 9.1 L1.1 9 L1.1 7 L3.1 6.9 L3.8 5.4 L2.4 3.8 L3.8 2.4 L5.4 3.8 Z"
        fill="none"
        strokeWidth={1.4}
        strokeLinejoin="round"
        className="stroke-current"
      />
      <circle cx={8} cy={8} r={2} fill="none" strokeWidth={1.4} className="stroke-current" />
    </svg>
  );
}
