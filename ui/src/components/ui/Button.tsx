import { cva, type VariantProps } from 'class-variance-authority';
import type { ButtonHTMLAttributes } from 'react';
import { cn } from '../../lib/cn';

const buttonVariants = cva(
  'inline-flex h-8 shrink-0 items-center justify-center gap-2 rounded-sm px-3 text-[13px] font-medium whitespace-nowrap transition-colors focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-accent disabled:opacity-50',
  {
    variants: {
      variant: {
        primary: 'bg-accent text-on-accent hover:bg-accent/85',
        secondary:
          'border border-line-strong bg-surface-raised text-ink hover:border-ink-faint hover:bg-surface-raised/70',
        hardware:
          'border border-line-strong bg-linear-to-b from-raised-from to-raised-to text-ink shadow-raised hover:border-ink-faint aria-pressed:border-accent aria-pressed:from-pressed-from aria-pressed:to-pressed-to aria-pressed:shadow-raised-on',
        ghost: 'h-auto px-0 text-ink-soft hover:text-ink',
      },
    },
    defaultVariants: { variant: 'secondary' },
  },
);

type ButtonProps = ButtonHTMLAttributes<HTMLButtonElement> & VariantProps<typeof buttonVariants>;

export function Button({ className, variant, type = 'button', ...props }: ButtonProps) {
  return <button type={type} className={cn(buttonVariants({ variant }), className)} {...props} />;
}
