import {
  useEffect,
  useId,
  useLayoutEffect,
  useRef,
  useState,
  type SyntheticEvent,
  type KeyboardEvent,
} from 'react';
import { createPortal } from 'react-dom';
import { cn } from '../../lib/cn';
import { Button } from './Button';
import { fieldClass } from './styles';
import { menuPosition } from './menuPosition';

/** A menu item that asks for a new name in place of the menu. */
export interface RenameRequest {
  /** The dialog's name, such as "Rename Kick". */
  title: string;
  /** The name shown now; the field starts with it. */
  value: string;
  /** Offers "Reset name", which saves null. */
  canReset: boolean;
  /** Called with the typed text, or null to reset. Not called when the text did not change. */
  onSave: (text: string | null) => void;
}

export type OptionsMenuItem =
  { label: string; run: () => unknown } | { label: string; rename: RenameRequest };

interface OptionsMenuProps {
  /** The ⋯ button's accessible name, such as "Sound options". */
  buttonLabel: string;
  /** The menu's accessible name. */
  menuLabel: string;
  items: readonly OptionsMenuItem[];
  /** Placement and visibility of the button. */
  buttonClassName?: string;
}

const panelClass =
  'fixed top-0 left-0 z-50 flex flex-col rounded-md border border-line-strong bg-panel shadow-[0_8px_24px_#000]';

/** A ⋯ button with a menu (docs/PLAN_M7.md). The menu lives in document.body, above every panel
    that would clip it, next to its button and inside the window. An item can ask for a name, in
    a small form that takes the menu's place. */
export function OptionsMenu({ buttonLabel, menuLabel, items, buttonClassName }: OptionsMenuProps) {
  const [open, setOpen] = useState(false);
  const [renaming, setRenaming] = useState<RenameRequest | null>(null);
  const [draft, setDraft] = useState('');
  const panelId = useId();
  const buttonRef = useRef<HTMLButtonElement>(null);
  const panelRef = useRef<HTMLDivElement>(null);
  const itemRefs = useRef<(HTMLButtonElement | null)[]>([]);
  const inputRef = useRef<HTMLInputElement>(null);

  const close = (returnFocus: boolean) => {
    setOpen(false);
    setRenaming(null);
    if (returnFocus) buttonRef.current?.focus();
  };

  // Placed before it is painted, again when the form takes the menu's place.
  useLayoutEffect(() => {
    const button = buttonRef.current;
    const panel = panelRef.current;
    if (!open || button === null || panel === null) return;
    const { left, top } = menuPosition(
      button.getBoundingClientRect(),
      { width: panel.offsetWidth, height: panel.offsetHeight },
      { width: window.innerWidth, height: window.innerHeight },
    );
    panel.style.left = `${String(left)}px`;
    panel.style.top = `${String(top)}px`;
  }, [open, renaming]);

  // The first item (or the name field) takes the focus. A click outside closes the menu, and so
  // does scrolling or resizing, which would leave it away from its button.
  useEffect(() => {
    if (!open) return;
    if (renaming === null) itemRefs.current[0]?.focus();
    else {
      inputRef.current?.focus();
      inputRef.current?.select();
    }
  }, [open, renaming]);

  useEffect(() => {
    if (!open) return;
    const closeOnOutsideClick = (event: PointerEvent) => {
      const target = event.target as Node;
      if (panelRef.current?.contains(target) || buttonRef.current?.contains(target)) return;
      setOpen(false);
      setRenaming(null);
    };
    const closeOnMove = (event: Event) => {
      if (event.target instanceof Node && panelRef.current?.contains(event.target)) return;
      setOpen(false);
      setRenaming(null);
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

  const choose = (item: OptionsMenuItem) => {
    if ('rename' in item) {
      setDraft(item.rename.value);
      setRenaming(item.rename);
      return;
    }
    close(true);
    void item.run();
  };

  const save = (event: SyntheticEvent) => {
    event.preventDefault();
    if (renaming !== null && draft !== renaming.value) renaming.onSave(draft);
    close(true);
  };

  const menu = (
    <div
      ref={panelRef}
      id={panelId}
      role="menu"
      aria-label={menuLabel}
      tabIndex={-1}
      onKeyDown={handleMenuKeyDown}
      className={cn(panelClass, 'min-w-40 py-1')}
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
            choose(item);
          }}
          className="px-3 py-1.5 text-left text-[12px] whitespace-nowrap text-ink-soft hover:bg-surface-raised hover:text-ink focus-visible:bg-surface-raised focus-visible:text-ink focus-visible:outline-none"
        >
          {item.label}
        </button>
      ))}
    </div>
  );

  const renameForm = renaming !== null && (
    <div
      ref={panelRef}
      id={panelId}
      role="dialog"
      aria-label={renaming.title}
      className={cn(panelClass, 'w-64 p-3')}
    >
      <form onSubmit={save} className="flex flex-col gap-2.5">
        <label className="flex flex-col gap-1 text-[11px] text-ink-muted">
          Name
          <input
            ref={inputRef}
            className={fieldClass}
            value={draft}
            maxLength={60}
            onChange={(event) => {
              setDraft(event.target.value);
            }}
            onKeyDown={(event) => {
              if (event.key !== 'Escape') return;
              event.preventDefault();
              close(true);
            }}
          />
        </label>
        <div className="flex justify-end gap-2">
          {renaming.canReset && (
            <Button
              onClick={() => {
                renaming.onSave(null);
                close(true);
              }}
            >
              Reset name
            </Button>
          )}
          <Button variant="primary" type="submit">
            Save
          </Button>
        </div>
      </form>
    </div>
  );

  return (
    <>
      <button
        ref={buttonRef}
        type="button"
        aria-label={buttonLabel}
        aria-haspopup="menu"
        aria-expanded={open}
        aria-controls={open ? panelId : undefined}
        onClick={() => {
          if (open) close(false);
          else setOpen(true);
        }}
        className={cn(
          'flex size-5 items-center justify-center rounded text-[13px] leading-none text-ink-muted',
          'hover:bg-surface-raised hover:text-ink focus-visible:outline-2 focus-visible:outline-accent',
          buttonClassName,
        )}
      >
        <span aria-hidden="true">⋯</span>
      </button>
      {open && createPortal(renaming === null ? menu : renameForm, document.body)}
    </>
  );
}
