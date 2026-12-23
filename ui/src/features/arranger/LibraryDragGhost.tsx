import { useAppStore } from '../../store/appStore';

/** Follows the pointer while a library groove is dragged towards the Grooves lane. */
export function LibraryDragGhost() {
  const drag = useAppStore((state) => state.libraryDrag);
  if (drag === null) return null;
  return (
    <div
      aria-hidden="true"
      className="pointer-events-none fixed z-50 rounded-sm border border-accent bg-accent-bg px-2 py-1 text-xs font-semibold text-accent-soft shadow-[0_0_14px_rgba(255,122,26,0.35)]"
      style={{ left: drag.clientX + 8, top: drag.clientY + 8 }}
    >
      {drag.name}
    </div>
  );
}
