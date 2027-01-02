import type { ReactNode } from 'react';

interface AppShellProps {
  topBar: ReactNode;
  library: ReactNode;
  /** The pads column; the editor shows it, the arranger uses the room for the timeline. */
  pads?: ReactNode;
  /** The work area, with its tabs. */
  children: ReactNode;
  /** In the Mixer tab the library folds into a rail; onToggleLibrary folds and unfolds it. */
  libraryFolded?: boolean;
  onToggleLibrary?: () => void;
}

/** The window layout of docs/BRAND.md: the top bar over the groove library (left), the work area
    and the pads column (right). The layout fills the window; it does not scale. In narrow windows
    the top bar closes its gaps, so the LED display keeps its room. */
export function AppShell({
  topBar,
  library,
  pads,
  children,
  libraryFolded = false,
  onToggleLibrary,
}: AppShellProps) {
  return (
    <div className="flex h-screen flex-col bg-base text-ink">
      <header className="relative z-10 flex h-[104px] shrink-0 items-center gap-4 border-b border-hardware-line bg-linear-to-b from-hardware-top to-panel px-6 shadow-[inset_0_1px_0_var(--color-hardware-highlight)] min-[1360px]:gap-6">
        {topBar}
      </header>
      <div className="flex min-h-0 flex-1">
        {libraryFolded ? (
          <nav
            aria-label="Groove library, folded"
            className="flex w-11 shrink-0 justify-center border-r border-line bg-surface pt-4"
          >
            <button
              type="button"
              aria-label="Show the groove library"
              onClick={onToggleLibrary}
              className="h-[120px] w-8 rounded-md border border-line-strong text-[11px] tracking-[0.12em] text-ink-muted [writing-mode:vertical-rl] hover:text-ink focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-accent"
            >
              LIBRARY
            </button>
          </nav>
        ) : (
          <aside
            aria-label="Groove library"
            className="flex w-[260px] shrink-0 flex-col overflow-hidden border-r border-line bg-surface"
          >
            {onToggleLibrary !== undefined && (
              <button
                type="button"
                onClick={onToggleLibrary}
                className="mx-4 mt-3 self-start text-[11px] tracking-[0.12em] text-ink-muted uppercase hover:text-ink focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-accent"
              >
                Fold library
              </button>
            )}
            {library}
          </aside>
        )}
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
