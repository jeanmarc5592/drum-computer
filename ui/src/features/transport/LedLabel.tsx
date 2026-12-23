import type { ReactNode } from 'react';

interface LedLabelProps {
  children: ReactNode;
  /** Makes it the label of a form control. */
  htmlFor?: string;
}

const labelClass = 'text-[10px] leading-4 tracking-[0.12em] text-led-label uppercase';

/** A label on the LED display, such as TEMPO or POSITION. */
export function LedLabel({ children, htmlFor }: LedLabelProps) {
  if (htmlFor !== undefined) {
    return (
      <label htmlFor={htmlFor} className={labelClass}>
        {children}
      </label>
    );
  }
  return <span className={labelClass}>{children}</span>;
}
