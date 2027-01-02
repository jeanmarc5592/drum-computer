import type { KeyboardEvent, PointerEvent } from 'react';
import { editSong } from '../../bridge/engine';
import type { Pattern } from '../../bridge/messages';
import { cn } from '../../lib/cn';
import { useAppStore } from '../../store/appStore';
import type { SongSelection } from '../../store/songSlice';
import { barCount } from '../editor/gridModel';
import { laneAction } from './laneKeys';
import { grooveLaneHeight, laneGrid } from './layout';
import { nextDragGroup, trackDrag } from '../../lib/trackDrag';
import { fillBackground } from './sectionColors';
import { clipAt, moveClips, removeClips, resizeClip, type Clip, type Song } from './songModel';

interface GrooveLaneProps {
  song: Song;
  zoom: number;
  totalBars: number;
  first: number;
  last: number;
  selection: SongSelection;
  onOpenClip: (id: string) => void;
  /** A double-click on an empty spot; the bar and how many bars are free there (at most 4). */
  onCreateAt?: ((bar: number, freeBars: number) => void) | undefined;
}

const densityBuckets = 8;
const densities = new WeakMap<Pattern, number[]>();

/** How busy each eighth of the groove is, 0–1, for the little bars in a clip. */
function densityOf(groove: Pattern): number[] {
  const cached = densities.get(groove);
  if (cached !== undefined) return cached;
  const counts = Array.from({ length: densityBuckets }, () => 0);
  for (const hit of groove.hits) {
    const bucket = Math.min(
      densityBuckets - 1,
      Math.floor((hit.tick / groove.lengthInTicks) * densityBuckets),
    );
    counts[bucket] = (counts[bucket] ?? 0) + 1;
  }
  const most = Math.max(1, ...counts);
  const result = counts.map((count) => count / most);
  densities.set(groove, result);
  return result;
}

function clipElementId(id: string): string {
  return `arranger-clip-${id}`;
}

/** The clips of the song. A drag moves the selected clips, the right edge changes the length. */
export function GrooveLane({
  song,
  zoom,
  totalBars,
  first,
  last,
  selection,
  onOpenClip,
  onCreateAt,
}: GrooveLaneProps) {
  const selectedIds = selection?.kind === 'clips' ? selection.ids : [];
  const visible = song.clips.filter(
    (clip) => clip.startBar < last && clip.startBar + clip.lengthBars > first,
  );

  const select = (ids: string[]) => {
    useAppStore.getState().songSelectionChanged(ids.length === 0 ? null : { kind: 'clips', ids });
  };

  const handleClipDown = (event: PointerEvent<HTMLDivElement>, clip: Clip) => {
    if (event.button !== 0) return;
    event.stopPropagation();
    if (event.shiftKey) {
      select(
        selectedIds.includes(clip.id)
          ? selectedIds.filter((id) => id !== clip.id)
          : [...selectedIds, clip.id],
      );
      return;
    }
    const ids = selectedIds.includes(clip.id) ? selectedIds : [clip.id];
    select(ids);
    const startSong = useAppStore.getState().song;
    const group = nextDragGroup('clip-move');
    trackDrag(event, {
      move: (dx) => {
        editSong(() => moveClips(startSong, ids, Math.round(dx / zoom)), { group });
      },
      end: (dragged) => {
        if (!dragged) select([clip.id]);
      },
    });
  };

  const handleResizeDown = (event: PointerEvent<HTMLDivElement>, clip: Clip) => {
    if (event.button !== 0) return;
    event.stopPropagation();
    select([clip.id]);
    const startSong = useAppStore.getState().song;
    const group = nextDragGroup('clip-resize');
    trackDrag(event, {
      move: (dx) => {
        editSong(() => resizeClip(startSong, clip.id, clip.lengthBars + Math.round(dx / zoom)), {
          group,
        });
      },
    });
  };

  const handleDoubleClick = (event: { clientX: number; currentTarget: HTMLElement }) => {
    if (onCreateAt === undefined) return;
    const bar = Math.floor(
      (event.clientX - event.currentTarget.getBoundingClientRect().left) / zoom,
    );
    if (bar < 0 || bar >= totalBars || clipAt(song, bar) !== undefined) return;
    const next = song.clips.find((clip) => clip.startBar > bar);
    const free = Math.min(4, (next?.startBar ?? totalBars) - bar);
    onCreateAt(bar, free);
  };

  const lastSelected = selectedIds.at(-1);
  const current = song.clips.findIndex((clip) => clip.id === lastSelected);

  const handleKeyDown = (event: KeyboardEvent<HTMLDivElement>) => {
    const action = laneAction(event, current, song.clips.length);
    if (action === null) return;
    event.preventDefault();
    const clip = song.clips[current];
    switch (action.kind) {
      case 'select': {
        const target = song.clips[action.index];
        if (target !== undefined) select([target.id]);
        break;
      }
      case 'move':
        editSong((next) => moveClips(next, selectedIds, action.delta));
        break;
      case 'resize':
        if (clip !== undefined)
          editSong((next) => resizeClip(next, clip.id, clip.lengthBars + action.delta));
        break;
      case 'open':
        if (clip !== undefined) onOpenClip(clip.id);
        break;
      case 'remove':
        editSong((next) => removeClips(next, selectedIds));
        break;
    }
  };

  return (
    <div
      role="listbox"
      aria-label="Grooves"
      data-drop-target="grooves"
      aria-multiselectable="true"
      aria-activedescendant={lastSelected === undefined ? undefined : clipElementId(lastSelected)}
      tabIndex={0}
      onKeyDown={handleKeyDown}
      onPointerDown={(event) => {
        if (event.button === 0 && !event.shiftKey) select([]);
      }}
      onDoubleClick={handleDoubleClick}
      className="relative rounded-md bg-panel focus-visible:outline-2 focus-visible:outline-accent"
      style={{ height: grooveLaneHeight, width: totalBars * zoom, ...laneGrid(zoom) }}
    >
      {visible.map((clip) => {
        const selected = selectedIds.includes(clip.id);
        const width = clip.lengthBars * zoom;
        const fillBars = clip.fill === null ? 0 : barCount(clip.fill);
        return (
          <div
            key={clip.id}
            id={clipElementId(clip.id)}
            role="option"
            tabIndex={-1}
            aria-selected={selected}
            aria-label={`${clip.groove.name}, bar ${String(clip.startBar + 1)}, ${String(clip.lengthBars)} bars`}
            onPointerDown={(event) => {
              handleClipDown(event, clip);
            }}
            onDoubleClick={(event) => {
              event.stopPropagation();
              onOpenClip(clip.id);
            }}
            className={cn(
              'absolute inset-y-0 flex cursor-grab flex-col justify-between overflow-hidden rounded-sm border p-2 select-none',
              selected
                ? 'border-accent bg-accent-bg shadow-[0_0_14px_rgba(255,122,26,0.35)]'
                : 'border-line-strong bg-surface-raised',
            )}
            style={{ left: clip.startBar * zoom + 1, width: width - 2 }}
          >
            {fillBars > 0 && (
              <div
                aria-hidden="true"
                className="absolute inset-y-0 right-0 flex items-end p-1 text-[10px] text-accent-soft"
                style={{ width: fillBars * zoom, background: fillBackground }}
              >
                {fillBars * zoom >= 24 ? 'Fill' : ''}
              </div>
            )}
            <span className="relative truncate text-xs font-semibold">{clip.groove.name}</span>
            {width >= 40 && (
              <div aria-hidden="true" className="relative flex h-7 items-end gap-0.5">
                {densityOf(clip.groove).map((density, index) => (
                  <div
                    key={index}
                    className="flex-1 rounded-[1px] bg-accent opacity-55"
                    style={{ height: `${String(Math.round(15 + density * 85))}%` }}
                  />
                ))}
              </div>
            )}
            <span className="relative font-mono text-[10px] text-ink-muted">
              {width >= 40 ? `${String(clip.lengthBars)} bars` : clip.lengthBars}
            </span>
            <div
              aria-hidden="true"
              data-testid="clip-resize"
              onPointerDown={(event) => {
                handleResizeDown(event, clip);
              }}
              className="absolute inset-y-0 right-0 w-1.5 cursor-ew-resize hover:bg-accent/40"
            />
          </div>
        );
      })}
    </div>
  );
}
