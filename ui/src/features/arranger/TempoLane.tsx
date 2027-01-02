import type { PointerEvent } from 'react';
import { editSong } from '../../bridge/engine';
import { cn } from '../../lib/cn';
import { useAppStore } from '../../store/appStore';
import type { SongSelection } from '../../store/songSlice';
import { laneGrid, tempoLaneHeight } from './layout';
import { nextDragGroup, trackDrag } from '../../lib/trackDrag';
import { addTempoChange, moveTempoChange, tempoAt, type Song } from './songModel';

interface TempoLaneProps {
  song: Song;
  zoom: number;
  totalBars: number;
  selection: SongSelection;
}

/** The song's tempo changes as a step line. A click adds a change with the tempo in force there;
    changes can be dragged to another bar. */
export function TempoLane({ song, zoom, totalBars, selection }: TempoLaneProps) {
  const changes = song.tempoChanges;
  const width = totalBars * zoom;
  const tempos = changes.map((change) => change.bpm);
  const low = Math.min(...tempos);
  const high = Math.max(...tempos);
  const yOf = (bpm: number) => (high === low ? 20 : 30 - ((bpm - low) / (high - low)) * 20);
  const path = changes
    .map((change, index) => {
      const x = change.bar * zoom;
      const y = yOf(change.bpm);
      return index === 0 ? `M0 ${String(y)}` : `H${String(x)} V${String(y)}`;
    })
    .join(' ');
  const selectedBar = selection?.kind === 'tempo' ? selection.bar : null;

  const select = (bar: number) => {
    useAppStore.getState().songSelectionChanged({ kind: 'tempo', bar });
  };

  const handleLaneDown = (event: PointerEvent<HTMLDivElement>) => {
    if (event.button !== 0) return;
    const rect = event.currentTarget.getBoundingClientRect();
    const bar = Math.floor((event.clientX - rect.left) / zoom);
    if (bar < 0 || bar >= totalBars) return;
    editSong((next) => addTempoChange(next, bar, tempoAt(next, bar)));
    select(bar);
  };

  const handleMarkerDown = (event: PointerEvent<HTMLButtonElement>, bar: number) => {
    if (event.button !== 0) return;
    event.stopPropagation();
    select(bar);
    if (bar === 0) return;
    const startSong = useAppStore.getState().song;
    const group = nextDragGroup('tempo-move');
    let target = bar;
    trackDrag(event, {
      move: (dx) => {
        target = Math.max(1, bar + Math.round(dx / zoom));
        editSong(() => moveTempoChange(startSong, bar, target), { group });
      },
      end: (dragged) => {
        if (dragged) select(target);
      },
    });
  };

  return (
    <div
      role="group"
      aria-label="Tempo"
      onPointerDown={handleLaneDown}
      className="relative cursor-copy rounded-md bg-panel"
      style={{ height: tempoLaneHeight, width, ...laneGrid(zoom) }}
    >
      {changes.map((change) => (
        <button
          key={change.bar}
          type="button"
          aria-label={`Tempo ${String(change.bpm)} BPM at bar ${String(change.bar + 1)}`}
          aria-pressed={change.bar === selectedBar}
          onPointerDown={(event) => {
            handleMarkerDown(event, change.bar);
          }}
          className={cn(
            'absolute rounded-sm px-1 font-mono text-[11px] text-led-soft focus-visible:outline-2 focus-visible:outline-accent',
            change.bar === 0 ? 'cursor-pointer' : 'cursor-grab',
            change.bar === selectedBar && 'bg-accent-bg outline-1 outline-accent',
          )}
          style={{ left: change.bar * zoom + 2, top: yOf(change.bpm) > 20 ? 2 : 22 }}
        >
          {/* The background keeps the bar lines away from the digits. It has no padding, so it does
              not cover the value of the bar before. */}
          <span className={cn(change.bar !== selectedBar && 'bg-panel')}>
            {Number.isInteger(change.bpm) ? change.bpm : change.bpm.toFixed(1)}
          </span>
        </button>
      ))}
      {/* Above the values, so their backgrounds do not cut the line. */}
      <svg
        width={width}
        height={tempoLaneHeight}
        aria-hidden="true"
        className="pointer-events-none absolute inset-0"
      >
        <path d={`${path} H${String(width)}`} fill="none" stroke="#FF7A1A" strokeWidth={2} />
      </svg>
    </div>
  );
}
