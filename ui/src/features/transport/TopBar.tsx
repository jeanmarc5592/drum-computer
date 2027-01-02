import { useState } from 'react';
import { editSong, updateTransport } from '../../bridge/engine';
import { Knob } from '../../components/ui/Knob';
import { useAppStore } from '../../store/appStore';
import {
  barAtTick,
  clipAt,
  sectionAt,
  setTempo,
  tempoAt,
  timeSignatureAt,
} from '../arranger/songModel';
import { AudioSettingsButton } from './AudioSettingsButton';
import { LedDisplay, type DisplayMessage } from './LedDisplay';
import { TransportButton } from './TransportButton';
import { useSpaceToTogglePlayback } from './useSpaceToTogglePlayback';

/** Humanize reaches ±20 ms and ±20 % at full amount (docs/PLAN_M3.md). */
const maxHumanizeMs = 20;
const maxHumanizePercent = 20;

const toPercent = (amount: number) => Math.round(amount * 100);
const fromPercent = (percent: number) => percent / 100;

function formatPercent(percent: number): string {
  return `${String(percent)} %`;
}

function formatSpread(percent: number, maximum: number, unit: string): string {
  const spread = Math.round((percent / 100) * maximum * 10) / 10;
  return `±${String(spread)} ${unit}`;
}

function PlayIcon() {
  return (
    <svg width="16" height="16" viewBox="0 0 16 16" aria-hidden="true" className="fill-led">
      <path d="M2 1 L15 8 L2 15 Z" />
    </svg>
  );
}

function StopIcon() {
  return (
    <svg width="14" height="14" viewBox="0 0 14 14" aria-hidden="true" className="fill-ink">
      <rect width="14" height="14" rx="2" />
    </svg>
  );
}

/** The front of the drum machine: name, transport buttons, LED display, knobs and the audio
    settings. Space starts and stops playback anywhere outside text fields. */
export function TopBar() {
  const transport = useAppStore((state) => state.transport);
  const playhead = useAppStore((state) => state.playhead);
  const actionError = useAppStore((state) => state.transportActionError);
  const patternName = useAppStore((state) => state.pattern?.name ?? state.groove.name);
  const kitName = useAppStore((state) => state.kit.kitName);
  const previewName = useAppStore(
    (state) => state.libraryGrooves.find((groove) => groove.id === state.previewId)?.name,
  );
  const inSong = useAppStore((state) => state.playSource === 'song');
  const song = useAppStore((state) => state.song);
  const project = useAppStore((state) => state.projectInfo);
  const songStartBar = useAppStore((state) => state.songStartBar);
  const [tempoError, setTempoError] = useState<string | null>(null);

  useSpaceToTogglePlayback();

  // In the Arranger tab the display follows the song at the playhead (docs/PLAN_M5.md).
  const songMoving = playhead.playing && !playhead.countingIn && previewName === undefined;
  const songBar = songMoving ? Math.floor(barAtTick(song, playhead.tick)) : songStartBar;
  const songText = [sectionAt(song, songBar)?.name, clipAt(song, songBar)?.groove.name]
    .filter((part) => part !== undefined)
    .join(' · ');

  const error = tempoError ?? actionError;
  const message: DisplayMessage =
    error !== null
      ? { label: 'Error', text: error, isError: true }
      : previewName !== undefined
        ? { label: 'Preview', text: previewName }
        : inSong
          ? { label: 'Song', text: (songText === '' ? song.name : songText).toUpperCase() }
          : {
              label: 'Groove',
              text: [patternName === '' ? 'No groove' : patternName, kitName]
                .filter((part) => part !== '')
                .join(' · '),
            };

  return (
    <>
      <div className="shrink-0">
        <h1 className="text-sm font-bold tracking-[0.2em] uppercase">Drum Computer</h1>
        <p className="mt-1.5 flex max-w-[180px] items-center gap-1.5 text-xs text-ink-soft">
          <span className="truncate" title={project.path === '' ? undefined : project.path}>
            {project.name}
          </span>
          {project.dirty && (
            <span
              role="img"
              aria-label="Unsaved changes"
              className="size-1.5 shrink-0 rounded-full bg-accent"
            />
          )}
        </p>
      </div>

      <div role="group" aria-label="Transport" className="flex shrink-0 gap-2">
        <TransportButton
          label="Stop"
          icon={<StopIcon />}
          onClick={() => {
            if (transport.playing) void updateTransport({ playing: false });
          }}
        />
        <TransportButton
          label="Play"
          pressed={transport.playing}
          icon={<PlayIcon />}
          onClick={() => {
            if (!transport.playing) void updateTransport({ playing: true });
          }}
        />
        <TransportButton
          label="Loop"
          caption="Loop"
          pressed={transport.loop}
          onClick={() => {
            void updateTransport({ loop: !transport.loop });
          }}
        />
        <TransportButton
          label="Metronome"
          caption="Click"
          pressed={transport.metronome}
          onClick={() => {
            void updateTransport({ metronome: !transport.metronome });
          }}
        />
        <TransportButton
          label="Count-in"
          caption="Count-in"
          pressed={transport.countIn}
          onClick={() => {
            void updateTransport({ countIn: !transport.countIn });
          }}
        />
      </div>

      <LedDisplay
        bpm={inSong ? tempoAt(song, songBar) : transport.bpm}
        onTempoChange={(bpm) => {
          setTempoError(null);
          // In the song, the tempo field changes the tempo change in force at the playhead.
          if (inSong) editSong((current) => setTempo(current, songBar, bpm));
          else void updateTransport({ bpm });
        }}
        onTempoInvalid={setTempoError}
        playhead={playhead}
        timeSignature={inSong ? timeSignatureAt(song, songBar) : transport.timeSignature}
        onTimeSignatureChange={(timeSignature) => {
          void updateTransport({ timeSignature });
        }}
        timeSignatureLocked={inSong}
        message={message}
      />

      <div className="flex shrink-0 gap-3.5">
        <Knob
          label="Groove volume"
          caption="Volume"
          value={toPercent(transport.grooveVolume)}
          min={0}
          max={100}
          defaultValue={100}
          formatValue={formatPercent}
          tooltipSide="below"
          onChange={(percent) => {
            void updateTransport({ grooveVolume: fromPercent(percent) });
          }}
        />
        <Knob
          label="Metronome volume"
          caption="Click"
          value={toPercent(transport.metronomeVolume)}
          min={0}
          max={100}
          defaultValue={100}
          formatValue={formatPercent}
          tooltipSide="below"
          onChange={(percent) => {
            void updateTransport({ metronomeVolume: fromPercent(percent) });
          }}
        />
        <Knob
          label="Humanize timing"
          caption="Timing"
          value={toPercent(transport.humanizeTiming)}
          min={0}
          max={100}
          defaultValue={0}
          formatValue={(percent) => formatSpread(percent, maxHumanizeMs, 'ms')}
          tooltipSide="below"
          onChange={(percent) => {
            void updateTransport({ humanizeTiming: fromPercent(percent) });
          }}
        />
        <Knob
          label="Humanize velocity"
          caption="Velocity"
          value={toPercent(transport.humanizeVelocity)}
          min={0}
          max={100}
          defaultValue={0}
          formatValue={(percent) => formatSpread(percent, maxHumanizePercent, '%')}
          tooltipSide="below"
          onChange={(percent) => {
            void updateTransport({ humanizeVelocity: fromPercent(percent) });
          }}
        />
      </div>

      <AudioSettingsButton />
    </>
  );
}
