import { useEffect, useId, useLayoutEffect, useRef, useState, type KeyboardEvent } from 'react';
import { createPortal } from 'react-dom';
import { choosePadSample, clearPadSample } from '../../bridge/engine';
import type { PadSampleState } from '../../bridge/messages';
import { cn } from '../../lib/cn';
import type { GmPad } from './gmPads';
import { menuPosition } from './menuPosition';

interface PadSoundMenuProps {
  pad: GmPad;
  sample: PadSampleState | undefined;
  /** Keeps the button visible without hover or focus: the pad has a sample or no sound. */
  prominent: boolean;
}

interface MenuItem {
  label: string;
  run: () => Promise<void>;
}

/** The small button in a pad's corner and its menu: load a sample onto the pad, or take it off
    so the kit's sound plays again (docs/PLAN_M7.md). */
export function PadSoundMenu({ pad, sample, prominent }: PadSoundMenuProps) {
  const [open, setOpen] = useState(false);
  const menuId = useId();
  const buttonRef = useRef<HTMLButtonElement>(null);
  const menuRef = useRef<HTMLDivElement>(null);
  const itemRefs = useRef<(HTMLButtonElement | null)[]>([]);

  const items: MenuItem[] = [
    {
      label:
        sample === undefined
          ? 'Load sample…'
          : sample.status === 'missing'
            ? 'Find sample…'
            : 'Replace sample…',
      run: () => choosePadSample(pad.note),
    },
    ...(sample === undefined
      ? []
      : [{ label: 'Back to kit sound', run: () => clearPadSample(pad.note) }]),
  ];

  const close = (returnFocus: boolean) => {
    setOpen(false);
    if (returnFocus) buttonRef.current?.focus();
  };

  // The menu lives in document.body, above the work area and outside the pad column, which
  // would clip it; it is placed next to its button before it is painted.
  useLayoutEffect(() => {
    const button = buttonRef.current;
    const menu = menuRef.current;
    if (!open || button === null || menu === null) return;
    const { left, top } = menuPosition(
      button.getBoundingClientRect(),
      { width: menu.offsetWidth, height: menu.offsetHeight },
      { width: window.innerWidth, height: window.innerHeight },
    );
    menu.style.left = `${String(left)}px`;
    menu.style.top = `${String(top)}px`;
  }, [open]);

  // The first item takes the focus when the menu opens. A click outside closes it, and so does
  // scrolling or resizing, which would leave it away from its button.
  useEffect(() => {
    if (!open) return;
    itemRefs.current[0]?.focus();
    const closeOnOutsideClick = (event: PointerEvent) => {
      const target = event.target as Node;
      if (menuRef.current?.contains(target) || buttonRef.current?.contains(target)) return;
      setOpen(false);
    };
    const closeOnMove = (event: Event) => {
      if (event.target instanceof Node && menuRef.current?.contains(event.target)) return;
      setOpen(false);
    };
    document.addEventListener('pointerdown', closeOnOutsideClick);
    window.addEventListener('scroll', closeOnMove, true);
    window.addEventListener('resize', closeOnMove);
    return () => {
      document.removeEventListener('pointerdown', closeOnOutsideClick);
      window.removeEventListener('scroll', closeOnMove, true);
      window.removeEventListener('resize', closeOnMove);
    };
  }, [open]);

  const handleMenuKeyDown = (event: KeyboardEvent<HTMLDivElement>) => {
    const focused = itemRefs.current.findIndex((item) => item === document.activeElement);
    const count = items.length;
    if (event.key === 'Escape') {
      event.preventDefault();
      close(true);
    } else if (event.key === 'ArrowDown') {
      event.preventDefault();
      itemRefs.current[(focused + 1) % count]?.focus();
    } else if (event.key === 'ArrowUp') {
      event.preventDefault();
      itemRefs.current[(focused - 1 + count) % count]?.focus();
    } else if (event.key === 'Tab') {
      close(false);
    }
  };

  return (
    <>
      <button
        ref={buttonRef}
        type="button"
        aria-label="Sound options"
        aria-haspopup="menu"
        aria-expanded={open}
        aria-controls={open ? menuId : undefined}
        onClick={() => {
          setOpen((wasOpen) => !wasOpen);
        }}
        className={cn(
          'absolute top-1 right-1 z-10 flex size-5 items-center justify-center rounded text-[13px] leading-none text-ink-muted',
          'hover:bg-surface-raised hover:text-ink focus-visible:opacity-100 focus-visible:outline-2 focus-visible:outline-accent',
          'group-hover:opacity-100',
          prominent || open ? 'opacity-100' : 'opacity-0',
        )}
      >
        <span aria-hidden="true">⋯</span>
      </button>
      {open &&
        createPortal(
          <div
            ref={menuRef}
            id={menuId}
            role="menu"
            aria-label={`${pad.name} sound`}
            tabIndex={-1}
            onKeyDown={handleMenuKeyDown}
            className="fixed top-0 left-0 z-50 flex min-w-40 flex-col rounded-md border border-line-strong bg-panel py-1 shadow-[0_8px_24px_#000]"
          >
            {items.map((item, index) => (
              <button
                key={item.label}
                ref={(element) => {
                  itemRefs.current[index] = element;
                }}
                type="button"
                role="menuitem"
                tabIndex={-1}
                onClick={() => {
                  close(true);
                  void item.run();
                }}
                className="px-3 py-1.5 text-left text-[12px] whitespace-nowrap text-ink-soft hover:bg-surface-raised hover:text-ink focus-visible:bg-surface-raised focus-visible:text-ink focus-visible:outline-none"
              >
                {item.label}
              </button>
            ))}
          </div>,
          document.body,
        )}
    </>
  );
}
