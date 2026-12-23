import type { KeyboardEvent, PointerEvent } from 'react';
import { editSong, setSongStart } from '../../bridge/engine';
import { songLimits } from '../../bridge/messages';
import { useAppStore } from '../../store/appStore';
import { rulerHeight } from './layout';
import { nextDragGroup, trackDrag } from '../../lib/trackDrag';
import { setLoopRange } from './songModel';

interface BarRulerProps {
  zoom: number;
  totalBars: number;
  first: number;
  last: number;
}

/** Bar numbers. A click sets the playhead, a drag marks the loop range and a double-click clears
    it (docs/PLAN_M5.md). */
export function BarRuler({ zoom, totalBars, first, last }: BarRulerProps) {
  const loopRange = useAppStore((state) => state.song.loopRange);
  const startBar = useAppStore((state) => state.songStartBar);
  const every = zoom < 16 ? 8 : zoom < 28 ? 4 : zoom < 52 ? 2 : 1;
  const labels: number[] = [];
  for (let bar = first - (first % every); bar < last; bar += every) labels.push(bar);

  const barAt = (event: { clientX: number }, element: HTMLElement) => {
    const bar = Math.floor((event.clientX - element.getBoundingClientRect().left) / zoom);
    return Math.min(totalBars - 1, Math.max(0, bar));
  };

  const handlePointerDown = (event: PointerEvent<HTMLDivElement>) => {
    if (event.button !== 0) return;
    const element = event.currentTarget;
    const from = barAt(event, element);
    const group = nextDragGroup('loop-range');
    trackDrag(event, {
      move: (_dx, _dy, move) => {
        const to = barAt(move, element);
        const range = { startBar: Math.min(from, to), endBar: Math.max(from, to) + 1 };
        editSong((song) => setLoopRange(song, range), { group });
      },
      end: (dragged) => {
        if (!dragged) void setSongStart(from);
      },
    });
  };

  const handleKeyDown = (event: KeyboardEvent<HTMLDivElement>) => {
    const targets: Record<string, number> = {
      ArrowRight: startBar + 1,
      ArrowLeft: startBar - 1,
      PageDown: startBar + 4,
      PageUp: startBar - 4,
      Home: 0,
    };
    const target = targets[event.key];
    if (target === undefined) return;
    event.preventDefault();
    void setSongStart(Math.min(Math.max(0, target), songLimits.maxBars - 1));
  };

  return (
    <div
      role="slider"
      tabIndex={0}
      aria-label="Playhead bar. Drag to set the loop range, double-click to clear it"
      aria-valuemin={1}
      aria-valuemax={songLimits.maxBars}
      aria-valuenow={startBar + 1}
      onPointerDown={handlePointerDown}
      onDoubleClick={() => {
        editSong((song) => setLoopRange(song, null));
      }}
      onKeyDown={handleKeyDown}
      className="relative cursor-pointer font-mono text-[10px] text-ink-faint select-none focus-visible:outline-2 focus-visible:outline-accent"
      style={{ height: rulerHeight, width: totalBars * zoom }}
    >
      {loopRange !== null && (
        <div
          data-testid="loop-range"
          className="absolute inset-y-0 rounded-sm border-b-2 border-accent bg-accent-bg"
          style={{
            left: loopRange.startBar * zoom,
            width: (loopRange.endBar - loopRange.startBar) * zoom,
          }}
        />
      )}
      {labels.map((bar) => (
        <span
          key={bar}
          className="absolute top-0 pl-[3px] text-ink-soft shadow-[inset_1px_0_0_var(--color-line-strong)]"
          style={{ left: bar * zoom, height: 14 }}
        >
          {bar + 1}
        </span>
      ))}
    </div>
  );
}
