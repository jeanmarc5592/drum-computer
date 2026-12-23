import { useId, useRef, useState, type KeyboardEvent, type ReactNode } from 'react';
import { cn } from '../../lib/cn';

interface Tab {
  id: string;
  label: string;
  content: ReactNode;
}

interface TabsProps {
  /** Accessible name of the tab list. */
  label: string;
  tabs: readonly Tab[];
  /** With onSelect, the parent decides which tab is selected. */
  selectedId?: string;
  onSelect?: (id: string) => void;
  className?: string;
}

/** The tab bar of the work area (docs/BRAND.md) with one panel for the selected tab. Follows the
    WAI-ARIA tabs pattern: only the selected tab is in the tab order, the arrow keys, Home and End
    move between tabs and select them. */
export function Tabs({ label, tabs, selectedId: controlledId, onSelect, className }: TabsProps) {
  const baseId = useId();
  const [ownId, setOwnId] = useState(tabs[0]?.id);
  const selectedId = controlledId ?? ownId;
  const setSelectedId = (id: string) => {
    setOwnId(id);
    onSelect?.(id);
  };
  const tabRefs = useRef(new Map<string, HTMLButtonElement>());

  const selected = tabs.find((tab) => tab.id === selectedId) ?? tabs[0];
  if (selected === undefined) return null;

  const tabId = (id: string) => `${baseId}-tab-${id}`;
  const panelId = (id: string) => `${baseId}-panel-${id}`;

  const select = (index: number) => {
    const tab = tabs[(index + tabs.length) % tabs.length];
    if (tab === undefined) return;
    setSelectedId(tab.id);
    tabRefs.current.get(tab.id)?.focus();
  };

  const handleKeyDown = (event: KeyboardEvent<HTMLButtonElement>, index: number) => {
    const targets: Record<string, number> = {
      ArrowRight: index + 1,
      ArrowLeft: index - 1,
      Home: 0,
      End: tabs.length - 1,
    };
    const target = targets[event.key];
    if (target === undefined) return;
    event.preventDefault();
    select(target);
  };

  return (
    <div className={cn('flex min-h-0 flex-1 flex-col', className)}>
      <div
        role="tablist"
        aria-label={label}
        className="flex shrink-0 items-center gap-1.5 border-b border-line px-5 py-2.5"
      >
        {tabs.map((tab, index) => {
          const isSelected = tab.id === selected.id;
          return (
            <button
              key={tab.id}
              ref={(element) => {
                if (element === null) tabRefs.current.delete(tab.id);
                else tabRefs.current.set(tab.id, element);
              }}
              type="button"
              role="tab"
              id={tabId(tab.id)}
              aria-selected={isSelected}
              aria-controls={panelId(tab.id)}
              tabIndex={isSelected ? 0 : -1}
              onClick={() => {
                setSelectedId(tab.id);
              }}
              onKeyDown={(event) => {
                handleKeyDown(event, index);
              }}
              className={cn(
                'flex h-8 items-center rounded-md border px-4 text-xs tracking-[0.06em] uppercase focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-accent',
                isSelected
                  ? 'border-accent bg-accent-bg font-semibold text-accent-soft'
                  : 'border-line-strong text-ink-soft hover:text-ink',
              )}
            >
              {tab.label}
            </button>
          );
        })}
      </div>
      <div
        role="tabpanel"
        id={panelId(selected.id)}
        aria-labelledby={tabId(selected.id)}
        tabIndex={0}
        className="min-h-0 flex-1 overflow-auto focus-visible:outline-2 focus-visible:-outline-offset-2 focus-visible:outline-accent"
      >
        {selected.content}
      </div>
    </div>
  );
}
