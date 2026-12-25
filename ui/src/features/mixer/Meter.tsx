import { cn } from '../../lib/cn';

const SEGMENTS = 28;

interface MeterProps {
  /** How much of the meter is lit, from 0 to 1 (see meterLevel). */
  level: number;
  className?: string;
}

/** A segmented peak meter in the hardware look (docs/BRAND.md): orange, lighter near the top. It
    is decoration for sighted users; the fader next to it carries the channel's name and value. */
export function Meter({ level, className }: MeterProps) {
  const lit = Math.round(Math.min(1, Math.max(0, level)) * SEGMENTS);
  return (
    <div
      aria-hidden="true"
      data-lit={lit}
      className={cn('flex w-2 flex-col-reverse gap-0.5', className)}
    >
      {Array.from({ length: SEGMENTS }, (_, index) => (
        <div
          key={index}
          className={cn(
            'flex-1 rounded-[1px]',
            index >= lit
              ? 'bg-[#1e1e23]'
              : index >= SEGMENTS - 3
                ? 'bg-[#ffd2a8]'
                : index >= SEGMENTS - 8
                  ? 'bg-[#ffa05c]'
                  : 'bg-accent',
          )}
        />
      ))}
    </div>
  );
}
