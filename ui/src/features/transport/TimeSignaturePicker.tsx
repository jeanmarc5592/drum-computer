import { useEffect, useId, useRef, useState, type FocusEvent, type KeyboardEvent } from 'react';
import { transportLimits, type TimeSignature } from '../../bridge/messages';
import { LedLabel } from './LedLabel';

interface TimeSignaturePickerProps {
  timeSignature: TimeSignature;
  onChange: (timeSignature: TimeSignature) => void;
  /** In the arranger the time signature comes from the clips and cannot be picked here. */
  disabled?: boolean;
}

const numerators = Array.from({ length: transportLimits.maxNumerator }, (_, index) => index + 1);

const selectClass =
  'h-8 rounded-md border border-line-strong bg-surface-raised px-2 font-mono text-ink focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-accent';

/** The time signature digits of the LED display. A click opens a small popover with the beats
    per bar and the beat unit; Escape, a click outside or moving the focus away closes it. */
export function TimeSignaturePicker({
  timeSignature,
  onChange,
  disabled = false,
}: TimeSignaturePickerProps) {
  const dialogId = useId();
  const [open, setOpen] = useState(false);
  const containerRef = useRef<HTMLDivElement>(null);
  const buttonRef = useRef<HTMLButtonElement>(null);
  const firstFieldRef = useRef<HTMLSelectElement>(null);
  const { numerator, denominator } = timeSignature;

  // Syncs with the DOM outside React: the focus on opening, and clicks anywhere in the window.
  useEffect(() => {
    if (!open) return;
    firstFieldRef.current?.focus();

    const closeOnOutsidePointer = (event: PointerEvent) => {
      if (event.target instanceof Node && containerRef.current?.contains(event.target) !== true) {
        setOpen(false);
      }
    };
    document.addEventListener('pointerdown', closeOnOutsidePointer);
    return () => {
      document.removeEventListener('pointerdown', closeOnOutsidePointer);
    };
  }, [open]);

  const closeAndFocusButton = () => {
    setOpen(false);
    buttonRef.current?.focus();
  };

  const closeOnEscape = (event: KeyboardEvent<HTMLSelectElement>) => {
    if (event.key !== 'Escape') return;
    event.stopPropagation();
    closeAndFocusButton();
  };

  const closeWhenFocusLeaves = (event: FocusEvent<HTMLDivElement>) => {
    const next = event.relatedTarget;
    if (next instanceof Node && containerRef.current?.contains(next) === true) return;
    if (next !== null) setOpen(false);
  };

  return (
    <div ref={containerRef} className="relative flex flex-col" onBlur={closeWhenFocusLeaves}>
      <LedLabel>Time</LedLabel>
      <button
        ref={buttonRef}
        type="button"
        aria-haspopup="dialog"
        aria-expanded={open}
        aria-controls={open ? dialogId : undefined}
        disabled={disabled}
        title={disabled ? 'The time signature comes from the clips' : undefined}
        onClick={() => {
          setOpen(!open);
        }}
        className="rounded-sm text-left font-mono text-[30px] leading-none font-bold text-led text-shadow-led focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-accent disabled:cursor-default"
      >
        <span className="sr-only">Time signature </span>
        {numerator}/{denominator}
      </button>

      {open && !disabled && (
        <div
          id={dialogId}
          role="dialog"
          aria-label="Time signature"
          className="absolute top-full left-0 z-20 mt-3 flex items-center gap-2 rounded-lg border border-line-strong bg-panel p-3 shadow-lg shadow-black/60"
        >
          <select
            ref={firstFieldRef}
            aria-label="Beats per bar"
            value={numerator}
            onChange={(event) => {
              onChange({ numerator: Number(event.target.value), denominator });
            }}
            onKeyDown={closeOnEscape}
            className={selectClass}
          >
            {numerators.map((value) => (
              <option key={value} value={value}>
                {value}
              </option>
            ))}
          </select>
          <span aria-hidden="true" className="text-ink-muted">
            /
          </span>
          <select
            aria-label="Beat unit"
            value={denominator}
            onChange={(event) => {
              onChange({ numerator, denominator: Number(event.target.value) });
            }}
            onKeyDown={closeOnEscape}
            className={selectClass}
          >
            {transportLimits.denominators.map((value) => (
              <option key={value} value={value}>
                {value}
              </option>
            ))}
          </select>
        </div>
      )}
    </div>
  );
}
