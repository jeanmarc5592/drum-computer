import { useState } from 'react';
import { fieldClass } from '../../components/ui/styles';
import { cn } from '../../lib/cn';

interface NumberFieldProps {
  label: string;
  value: number;
  min: number;
  max: number;
  step?: number;
  /** Called with a value within min..max when the field is left or Enter is pressed. */
  onCommit: (value: number) => void;
  className?: string;
}

/** A number input that changes the song only when the typing is done, so one edit is one undo
    step. Invalid input goes back to the current value. */
export function NumberField({
  label,
  value,
  min,
  max,
  step = 1,
  onCommit,
  className,
}: NumberFieldProps) {
  const [draft, setDraft] = useState<string | null>(null);

  const commit = () => {
    if (draft === null) return;
    const parsed = Number(draft);
    setDraft(null);
    if (draft.trim() === '' || !Number.isFinite(parsed)) return;
    const clamped = Math.min(max, Math.max(min, parsed));
    if (clamped !== value) onCommit(clamped);
  };

  return (
    <input
      type="number"
      aria-label={label}
      value={draft ?? String(value)}
      min={min}
      max={max}
      step={step}
      onChange={(event) => {
        setDraft(event.target.value);
      }}
      onBlur={commit}
      onKeyDown={(event) => {
        if (event.key === 'Enter') commit();
        if (event.key === 'Escape') setDraft(null);
      }}
      className={cn(fieldClass, 'w-24 font-mono', className)}
    />
  );
}
