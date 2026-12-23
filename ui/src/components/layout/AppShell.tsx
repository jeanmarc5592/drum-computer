import type { ReactNode } from 'react';

interface AppShellProps {
  topBar: ReactNode;
  library: ReactNode;
  /** The pads column; the editor shows it, the arranger uses the room for the timeline. */
  pads?: ReactNode;
  /** The work area, with its tabs. */
  children: ReactNode;
}

/** The window layout of docs/BRAND.md: the top bar over the groove library (left), the work area
    and the pads column (right). The layout fills the window; it does not scale. */
export function AppShell({ topBar, library, pads, children }: AppShellProps) {
  return (
    <div className="flex h-screen flex-col bg-base text-ink">
      <header className="relative z-10 flex h-[104px] shrink-0 items-center gap-6 border-b border-hardware-line bg-linear-to-b from-hardware-top to-panel px-6 shadow-[inset_0_1px_0_var(--color-hardware-highlight)]">
        {topBar}
      </header>
      <div className="flex min-h-0 flex-1">
        <aside
          aria-label="Groove library"
          className="flex w-[260px] shrink-0 flex-col overflow-hidden border-r border-line bg-surface"
        >
          {library}
        </aside>
        <main className="flex min-w-0 flex-1 flex-col bg-canvas">{children}</main>
        {pads !== undefined && (
          <aside
            aria-label="Pads"
            className="flex w-[260px] shrink-0 flex-col gap-3 overflow-y-auto border-l border-line bg-surface p-4"
          >
            {pads}
          </aside>
        )}
      </div>
    </div>
  );
}
