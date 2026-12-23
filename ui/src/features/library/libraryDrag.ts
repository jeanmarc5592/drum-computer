import type { PointerEvent } from 'react';
import { addLibraryGrooveToSong } from '../../bridge/engine';
import type { LibraryGroove } from '../../bridge/messages';
import { useAppStore } from '../../store/appStore';
import { trackDrag } from '../../lib/trackDrag';

/** The attribute that marks the Grooves lane as the place to drop library grooves. */
export const grooveDropTarget = 'grooves';

/** Drags a library groove onto the Grooves lane with pointer events, which behave the same in
    the WebViews of macOS and Windows (docs/PLAN_M5.md). */
export function startLibraryDrag(event: PointerEvent<HTMLElement>, groove: LibraryGroove): void {
  const store = useAppStore.getState();
  if (event.button !== 0 || store.workTab !== 'arranger') return;
  trackDrag(event, {
    move: (_dx, _dy, move) => {
      useAppStore.getState().libraryDragged({
        id: groove.id,
        name: groove.name,
        clientX: move.clientX,
        clientY: move.clientY,
      });
    },
    end: (dragged, up) => {
      useAppStore.getState().libraryDragged(null);
      if (!dragged) return;
      const lane = document
        .elementFromPoint(up.clientX, up.clientY)
        ?.closest<HTMLElement>(`[data-drop-target="${grooveDropTarget}"]`);
      if (lane === null || lane === undefined) return;
      const zoom = useAppStore.getState().arrangerZoom;
      const bar = Math.floor((up.clientX - lane.getBoundingClientRect().left) / zoom);
      void addLibraryGrooveToSong(groove.id, Math.max(0, bar));
    },
  });
}
