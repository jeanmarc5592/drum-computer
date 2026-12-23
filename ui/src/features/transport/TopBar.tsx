import { useState } from 'react';
import { updateTransport } from '../../bridge/engine';
import { Knob } from '../../components/ui/Knob';
import { useAppStore } from '../../store/appStore';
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

/** The front of the drum machine: name, transport buttons, LED display and knobs. Space starts
    and stops playback anywhere outside text fields. */
export function TopBar() {
  const transport = useAppStore((state) => state.transport);
  const playhead = useAppStore((state) => state.playhead);
  const actionError = useAppStore((state) => state.transportActionError);
  const patternName = useAppStore((state) => state.pattern?.name ?? state.groove.name);
  const kitName = useAppStore((state) => state.kit.kitName);
  const previewName = useAppStore(
    (state) => state.libraryGrooves.find((groove) => groove.id === state.previewId)?.name,
  );
  const [tempoError, setTempoError] = useState<string | null>(null);

  useSpaceToTogglePlayback();

  const error = tempoError ?? actionError;
  const message: DisplayMessage =
    error !== null
      ? { label: 'Error', text: error, isError: true }
      : previewName !== undefined
        ? { label: 'Preview', text: previewName }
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
        <p className="mt-1 font-mono text-[10px] tracking-[0.1em] text-ink-faint">ROCK / METAL</p>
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
        bpm={transport.bpm}
        onTempoChange={(bpm) => {
          setTempoError(null);
          void updateTransport({ bpm });
        }}
        onTempoInvalid={setTempoError}
        playhead={playhead}
        timeSignature={transport.timeSignature}
        onTimeSignatureChange={(timeSignature) => {
          void updateTransport({ timeSignature });
        }}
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
          onChange={(percent) => {
            void updateTransport({ humanizeVelocity: fromPercent(percent) });
          }}
        />
      </div>
    </>
  );
}
