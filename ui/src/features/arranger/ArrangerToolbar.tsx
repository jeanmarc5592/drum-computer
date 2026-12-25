import { useState, type ReactNode } from 'react';
import { editSong } from '../../bridge/engine';
import { Button } from '../../components/ui/Button';
import { fieldClass } from '../../components/ui/styles';
import { useAppStore } from '../../store/appStore';
import { arrangerZoom } from '../../store/songSlice';
import { nextZoom } from './layout';
import {
  addSection,
  duplicateClips,
  duplicateSection,
  removeClips,
  removeSection,
  removeTempoChange,
  sectionLabels,
  sectionTypes,
  type SectionType,
} from './songModel';

const defaultSectionBars = 8;

interface ArrangerToolbarProps {
  /** "+ New groove", once the arranger can create clips. */
  newGroove?: ReactNode | undefined;
}

/** Song-wide actions: sections, duplicate and remove for the selection, zoom and follow. */
export function ArrangerToolbar({ newGroove }: ArrangerToolbarProps) {
  const selection = useAppStore((state) => state.songSelection);
  const zoom = useAppStore((state) => state.arrangerZoom);
  const follow = useAppStore((state) => state.followPlayhead);
  const hasClips = useAppStore((state) => state.song.clips.length > 0);
  const [sectionType, setSectionType] = useState<SectionType>('verse');

  const addSelectedSection = () => {
    const { song, songSelection, songStartBar, songSelectionChanged } = useAppStore.getState();
    const selected =
      songSelection?.kind === 'clips'
        ? song.clips.filter((clip) => songSelection.ids.includes(clip.id))
        : [];
    const first = selected[0];
    const start = first?.startBar ?? songStartBar;
    const end =
      first === undefined
        ? songStartBar + defaultSectionBars
        : Math.max(...selected.map((clip) => clip.startBar + clip.lengthBars));
    const next = addSection(song, sectionType, start, end - start);
    editSong(() => next);
    const added = next.sections.find((section) => section.startBar === start);
    if (added !== undefined && next !== song)
      songSelectionChanged({ kind: 'section', id: added.id });
  };

  const duplicate = () => {
    const { song, songSelection, songSelectionChanged } = useAppStore.getState();
    if (songSelection?.kind === 'section') {
      const result = duplicateSection(song, songSelection.id);
      editSong(() => result.song);
      if (result.id !== null) songSelectionChanged({ kind: 'section', id: result.id });
    } else if (songSelection?.kind === 'clips') {
      const result = duplicateClips(song, songSelection.ids);
      editSong(() => result.song);
      if (result.ids.length > 0) songSelectionChanged({ kind: 'clips', ids: result.ids });
    }
  };

  const remove = () => {
    const { songSelection, songSelectionChanged } = useAppStore.getState();
    if (songSelection === null) return;
    editSong((song) => {
      switch (songSelection.kind) {
        case 'section':
          return removeSection(song, songSelection.id);
        case 'clips':
          return removeClips(song, songSelection.ids);
        case 'tempo':
          return removeTempoChange(song, songSelection.bar);
      }
    });
    songSelectionChanged(null);
  };

  const canDuplicate = selection !== null && selection.kind !== 'tempo';
  const canRemove = selection !== null && !(selection.kind === 'tempo' && selection.bar === 0);

  return (
    <div
      role="toolbar"
      aria-label="Arranger"
      className="flex shrink-0 flex-wrap items-center gap-3 border-b border-line bg-panel px-5 py-2.5 text-ink-muted"
    >
      {newGroove}
      <select
        aria-label="Section type"
        value={sectionType}
        onChange={(event) => {
          setSectionType(event.target.value as SectionType);
        }}
        className={fieldClass}
      >
        {sectionTypes.map((type) => (
          <option key={type} value={type}>
            {sectionLabels[type]}
          </option>
        ))}
      </select>
      <Button onClick={addSelectedSection}>Add section</Button>
      <Button onClick={duplicate} disabled={!canDuplicate}>
        Duplicate
      </Button>
      <Button onClick={remove} disabled={!canRemove}>
        Remove
      </Button>
      <div className="flex-1" />
      <span>Zoom</span>
      <Button
        aria-label="Zoom out"
        className="w-8 px-0"
        disabled={zoom <= arrangerZoom.min}
        onClick={() => {
          useAppStore.getState().arrangerZoomChanged(nextZoom(zoom, -1));
        }}
      >
        −
      </Button>
      <Button
        aria-label="Zoom in"
        className="w-8 px-0"
        disabled={zoom >= arrangerZoom.max}
        onClick={() => {
          useAppStore.getState().arrangerZoomChanged(nextZoom(zoom, 1));
        }}
      >
        +
      </Button>
      <Button
        aria-pressed={follow}
        className="aria-pressed:border-accent aria-pressed:bg-accent-bg aria-pressed:text-accent-soft"
        onClick={() => {
          useAppStore.getState().followPlayheadChanged(!follow);
        }}
      >
        Follow playhead
      </Button>
      <Button
        disabled={!hasClips}
        onClick={() => {
          useAppStore.getState().exportDialogOpened('song');
        }}
      >
        Export…
      </Button>
    </div>
  );
}
