import { useRef, type KeyboardEvent } from 'react';
import { cn } from '../../lib/cn';

interface SegmentedOption {
  value: string;
  label: string;
}

interface SegmentedControlProps {
  label: string;
  options: readonly SegmentedOption[];
  value: string;
  onChange: (value: string) => void;
  className?: string;
}

/** A row of mutually exclusive options, such as the style filter (docs/BRAND.md). A radio group:
    only the checked option is in the tab order, and the arrow keys move and select. More than
    four options wrap into further rows. */
export function SegmentedControl({
  label,
  options,
  value,
  onChange,
  className,
}: SegmentedControlProps) {
  const buttons = useRef(new Map<string, HTMLButtonElement>());
  const checkedIndex = Math.max(
    0,
    options.findIndex((option) => option.value === value),
  );

  const handleKeyDown = (event: KeyboardEvent<HTMLButtonElement>, index: number) => {
    const offsets: Record<string, number> = {
      ArrowRight: 1,
      ArrowDown: 1,
      ArrowLeft: -1,
      ArrowUp: -1,
    };
    const offset = offsets[event.key];
    if (offset === undefined) return;
    event.preventDefault();
    const next = options[(index + offset + options.length) % options.length];
    if (next === undefined) return;
    onChange(next.value);
    buttons.current.get(next.value)?.focus();
  };

  return (
    <div
      role="radiogroup"
      aria-label={label}
      className={cn('grid overflow-hidden rounded-md border border-line-strong', className)}
      style={{
        gridTemplateColumns: `repeat(${String(Math.min(4, options.length))}, minmax(0, 1fr))`,
      }}
    >
      {options.map((option, index) => {
        const checked = index === checkedIndex;
        return (
          <button
            key={option.value}
            ref={(element) => {
              if (element === null) buttons.current.delete(option.value);
              else buttons.current.set(option.value, element);
            }}
            type="button"
            role="radio"
            aria-checked={checked}
            tabIndex={checked ? 0 : -1}
            onClick={() => {
              onChange(option.value);
            }}
            onKeyDown={(event) => {
              handleKeyDown(event, index);
            }}
            className={cn(
              'h-8 truncate px-1 text-xs font-semibold tracking-[0.06em] uppercase focus-visible:outline-2 focus-visible:-outline-offset-2 focus-visible:outline-accent',
              checked ? 'bg-accent text-on-accent' : 'text-ink-soft hover:text-ink',
            )}
          >
            {option.label}
          </button>
        );
      })}
    </div>
  );
}
