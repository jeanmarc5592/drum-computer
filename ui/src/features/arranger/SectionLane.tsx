import type { KeyboardEvent, PointerEvent } from 'react';
import { editSong } from '../../bridge/engine';
import { cn } from '../../lib/cn';
import { useAppStore } from '../../store/appStore';
import type { SongSelection } from '../../store/songSlice';
import { laneAction } from './laneKeys';
import { laneGrid, sectionLaneHeight } from './layout';
import { nextDragGroup, trackDrag } from '../../lib/trackDrag';
import { sectionColors } from './sectionColors';
import { moveSection, removeSection, type Section, type Song } from './songModel';

interface SectionLaneProps {
  song: Song;
  zoom: number;
  totalBars: number;
  first: number;
  last: number;
  selection: SongSelection;
}

function sectionElementId(id: string): string {
  return `arranger-section-${id}`;
}

/** The song's sections. A drag moves a section with its clips and tempo changes. */
export function SectionLane({ song, zoom, totalBars, first, last, selection }: SectionLaneProps) {
  const selectedId = selection?.kind === 'section' ? selection.id : null;
  const visible = song.sections.filter(
    (section) => section.startBar < last && section.startBar + section.lengthBars > first,
  );

  const select = (id: string | null) => {
    useAppStore.getState().songSelectionChanged(id === null ? null : { kind: 'section', id });
  };

  const handleDown = (event: PointerEvent<HTMLDivElement>, section: Section) => {
    if (event.button !== 0) return;
    event.stopPropagation();
    select(section.id);
    const startSong = useAppStore.getState().song;
    const group = nextDragGroup('section-move');
    trackDrag(event, {
      move: (dx) => {
        editSong(
          () => moveSection(startSong, section.id, section.startBar + Math.round(dx / zoom)),
          { group },
        );
      },
    });
  };

  const current = song.sections.findIndex((section) => section.id === selectedId);

  const handleKeyDown = (event: KeyboardEvent<HTMLDivElement>) => {
    const action = laneAction(event, current, song.sections.length);
    if (action === null || action.kind === 'resize' || action.kind === 'open') return;
    event.preventDefault();
    const section = song.sections[current];
    switch (action.kind) {
      case 'select':
        select(song.sections[action.index]?.id ?? null);
        break;
      case 'move':
        if (section !== undefined)
          editSong((next) => moveSection(next, section.id, section.startBar + action.delta));
        break;
      case 'remove':
        if (section !== undefined) editSong((next) => removeSection(next, section.id));
        break;
    }
  };

  return (
    <div
      role="listbox"
      aria-label="Sections"
      aria-activedescendant={selectedId === null ? undefined : sectionElementId(selectedId)}
      tabIndex={0}
      onKeyDown={handleKeyDown}
      onPointerDown={(event) => {
        if (event.button === 0) select(null);
      }}
      className="relative rounded-md bg-panel focus-visible:outline-2 focus-visible:outline-accent"
      style={{ height: sectionLaneHeight, width: totalBars * zoom, ...laneGrid(zoom) }}
    >
      {visible.map((section) => {
        const colors = sectionColors[section.type];
        const selected = section.id === selectedId;
        return (
          <div
            key={section.id}
            id={sectionElementId(section.id)}
            role="option"
            tabIndex={-1}
            aria-selected={selected}
            aria-label={`${section.name}, bars ${String(section.startBar + 1)} to ${String(section.startBar + section.lengthBars)}`}
            onPointerDown={(event) => {
              handleDown(event, section);
            }}
            className={cn(
              'absolute inset-y-0 flex cursor-grab items-center overflow-hidden rounded-sm px-2 text-[11px] font-semibold whitespace-nowrap select-none',
              selected && 'outline-2 -outline-offset-2 outline-accent',
            )}
            style={{
              left: section.startBar * zoom + 1,
              width: section.lengthBars * zoom - 2,
              background: colors.background,
              color: colors.text,
            }}
          >
            {section.name}
          </div>
        );
      })}
    </div>
  );
}
