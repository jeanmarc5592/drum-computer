import { useEffect, useLayoutEffect, useRef, useState, type ReactNode } from 'react';
import { redoSong, undoSong } from '../../bridge/engine';
import { panelLabelClass } from '../../components/ui/styles';
import { useAppStore } from '../../store/appStore';
import { useUndoShortcuts } from '../editor/useUndoShortcuts';
import { ArrangerToolbar } from './ArrangerToolbar';
import { BarRuler } from './BarRuler';
import { GrooveLane } from './GrooveLane';
import {
  barsInView,
  formatDuration,
  grooveLaneHeight,
  laneGap,
  laneLabelWidth,
  rulerHeight,
  sectionLaneHeight,
  tempoLaneHeight,
  timeLaneHeight,
  timelineBars,
} from './layout';
import { SectionLane } from './SectionLane';
import { SongInspector } from './SongInspector';
import { barAtTick, songDurationSeconds, songLengthBars, type Clip } from './songModel';
import { TempoLane } from './TempoLane';
import { TimeLane } from './TimeLane';

interface ArrangerProps {
  onOpenClip: (id: string) => void;
  /** A double-click on an empty spot of the Grooves lane. */
  onCreateAt?: (bar: number, freeBars: number) => void;
  newGroove?: ReactNode;
  fillPicker?: (clip: Clip) => ReactNode;
}

const lanesHeight =
  rulerHeight +
  sectionLaneHeight +
  grooveLaneHeight +
  tempoLaneHeight +
  timeLaneHeight +
  4 * laneGap;

function LaneLabel({ children, height }: { children: string; height: number }) {
  return (
    <div
      aria-hidden="true"
      className={`${panelLabelClass} sticky left-0 z-10 flex shrink-0 items-center bg-canvas tracking-[0.08em]`}
      style={{ width: laneLabelWidth, height }}
    >
      {children}
    </div>
  );
}

/** The song timeline (docs/PLAN_M5.md): toolbar, lanes with the playhead, and the inspector. */
export function Arranger({ onOpenClip, onCreateAt, newGroove, fillPicker }: ArrangerProps) {
  const song = useAppStore((state) => state.song);
  const selection = useAppStore((state) => state.songSelection);
  const zoom = useAppStore((state) => state.arrangerZoom);
  const follow = useAppStore((state) => state.followPlayhead);
  const startBar = useAppStore((state) => state.songStartBar);
  const playhead = useAppStore((state) => state.playhead);
  const previewing = useAppStore((state) => state.previewId !== '');
  const syncError = useAppStore((state) => state.songSyncError);
  const scroller = useRef<HTMLDivElement>(null);
  const [view, setView] = useState({ left: 0, width: 0 });

  useUndoShortcuts(undoSong, redoSong);

  useLayoutEffect(() => {
    const measure = () => {
      const element = scroller.current;
      if (element !== null) setView({ left: element.scrollLeft, width: element.clientWidth });
    };
    measure();
    window.addEventListener('resize', measure);
    return () => {
      window.removeEventListener('resize', measure);
    };
  }, []);

  const lengthBars = songLengthBars(song);
  const totalBars = timelineBars(
    Math.max(lengthBars, song.loopRange?.endBar ?? 0, startBar + 1),
    view.width,
    zoom,
  );
  const { first, last } = barsInView(
    Math.max(0, view.left - laneLabelWidth),
    view.width,
    zoom,
    totalBars,
  );

  const moving = playhead.playing && !playhead.countingIn && !previewing;
  const playheadBar = moving ? barAtTick(song, playhead.tick) : startBar;
  const playheadX = laneLabelWidth + playheadBar * zoom;

  // Follow playhead: keep the line in view while playing.
  useEffect(() => {
    const element = scroller.current;
    if (!moving || !follow || element === null || element.clientWidth === 0) return;
    const visibleStart = element.scrollLeft + laneLabelWidth;
    const visibleEnd = element.scrollLeft + element.clientWidth;
    if (playheadX < visibleStart || playheadX > visibleEnd - 40)
      element.scrollLeft = Math.max(0, playheadX - laneLabelWidth - 40);
  }, [moving, follow, playheadX]);

  const laneProps = { song, zoom, totalBars, first, last, selection };

  return (
    <section aria-label="Arranger" className="flex min-h-full flex-col">
      <div className="flex items-center justify-end px-5 pt-2.5 text-ink-muted">
        <span>
          {`${song.name} · `}
          <span className="font-mono">
            {`${String(lengthBars)} bars · ${formatDuration(songDurationSeconds(song))}`}
          </span>
        </span>
      </div>
      <ArrangerToolbar newGroove={newGroove} />
      {syncError !== null && (
        <p role="alert" className="px-5 pt-2 text-danger">
          {syncError}
        </p>
      )}
      <div
        ref={scroller}
        onScroll={(event) => {
          setView({
            left: event.currentTarget.scrollLeft,
            width: event.currentTarget.clientWidth,
          });
        }}
        className="overflow-x-auto px-5 pt-4 pb-2"
      >
        <div
          className="relative flex flex-col"
          style={{ width: laneLabelWidth + totalBars * zoom, gap: laneGap }}
        >
          <div className="flex">
            <LaneLabel height={rulerHeight}>{''}</LaneLabel>
            <BarRuler zoom={zoom} totalBars={totalBars} first={first} last={last} />
          </div>
          <div className="flex">
            <LaneLabel height={sectionLaneHeight}>Sections</LaneLabel>
            <SectionLane {...laneProps} />
          </div>
          <div className="flex">
            <LaneLabel height={grooveLaneHeight}>Grooves</LaneLabel>
            <GrooveLane {...laneProps} onOpenClip={onOpenClip} onCreateAt={onCreateAt} />
          </div>
          <div className="flex">
            <LaneLabel height={tempoLaneHeight}>Tempo</LaneLabel>
            <TempoLane song={song} zoom={zoom} totalBars={totalBars} selection={selection} />
          </div>
          <div className="flex">
            <LaneLabel height={timeLaneHeight}>Time</LaneLabel>
            <TimeLane song={song} zoom={zoom} totalBars={totalBars} />
          </div>
          <div
            data-testid="song-playhead"
            aria-hidden="true"
            className="pointer-events-none absolute top-0 z-20 w-0.5 bg-ink shadow-[0_0_8px_rgba(236,236,238,0.5)]"
            style={{ left: playheadX, height: lanesHeight }}
          />
        </div>
      </div>
      <SongInspector onOpenClip={onOpenClip} fillPicker={fillPicker} />
    </section>
  );
}
