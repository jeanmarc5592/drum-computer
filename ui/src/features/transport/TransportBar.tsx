import { useState } from 'react';
import { togglePlayback, updateTransport } from '../../bridge/engine';
import { transportLimits, type Playhead } from '../../bridge/messages';
import { Button } from '../../components/ui/Button';
import { useAppStore } from '../../store/appStore';
import { useSpaceToTogglePlayback } from './useSpaceToTogglePlayback';
import { VolumeSlider } from './VolumeSlider';

const numerators = Array.from({ length: transportLimits.maxNumerator }, (_, index) => index + 1);

function positionText(playhead: Playhead): string {
  if (!playhead.playing) return 'Stopped';
  const beat = `Beat ${String(playhead.beat + 1)}`;
  return playhead.countingIn ? `Count-in · ${beat}` : `Bar ${String(playhead.bar + 1)} · ${beat}`;
}

function Toggle({
  label,
  checked,
  onChange,
}: {
  label: string;
  checked: boolean;
  onChange: (checked: boolean) => void;
}) {
  return (
    <label className="flex items-center gap-2 text-sm">
      <input
        type="checkbox"
        checked={checked}
        onChange={(event) => {
          onChange(event.target.checked);
        }}
        className="size-4 accent-accent"
      />
      {label}
    </label>
  );
}

export function TransportBar() {
  const transport = useAppStore((state) => state.transport);
  const playhead = useAppStore((state) => state.playhead);
  const actionError = useAppStore((state) => state.transportActionError);
  const [tempoDraft, setTempoDraft] = useState<string | null>(null);
  const [tempoError, setTempoError] = useState<string | null>(null);

  useSpaceToTogglePlayback();

  const commitTempo = () => {
    if (tempoDraft === null) return;
    const bpm = Number(tempoDraft);
    setTempoDraft(null);

    if (
      tempoDraft.trim() === '' ||
      !(bpm >= transportLimits.minBpm && bpm <= transportLimits.maxBpm)
    ) {
      setTempoError(
        `The tempo must be between ${String(transportLimits.minBpm)} and ${String(transportLimits.maxBpm)} BPM`,
      );
      return;
    }

    setTempoError(null);
    if (bpm !== transport.bpm) void updateTransport({ bpm });
  };

  const { numerator, denominator } = transport.timeSignature;
  const error = tempoError ?? actionError;

  return (
    <section
      aria-labelledby="transport-heading"
      className="flex flex-col gap-4 rounded-lg bg-surface-raised p-6"
    >
      <h2 id="transport-heading" className="text-lg font-semibold">
        Transport
      </h2>

      <div className="flex flex-wrap items-center gap-6">
        <Button
          className="w-20"
          onClick={() => {
            void togglePlayback();
          }}
        >
          {transport.playing ? 'Stop' : 'Play'}
        </Button>

        <p role="status" className="w-36 font-mono text-sm tabular-nums">
          {positionText(playhead)}
        </p>

        <label className="flex items-center gap-2 text-sm">
          <span>Tempo</span>
          <input
            type="number"
            min={transportLimits.minBpm}
            max={transportLimits.maxBpm}
            step="any"
            value={tempoDraft ?? transport.bpm}
            onChange={(event) => {
              setTempoDraft(event.target.value);
            }}
            onBlur={commitTempo}
            onKeyDown={(event) => {
              if (event.key === 'Enter') commitTempo();
            }}
            className="w-20 rounded-md bg-surface px-2 py-1 tabular-nums"
          />
          <span className="text-ink-muted">BPM</span>
        </label>

        <div className="flex items-center gap-1 text-sm">
          <select
            aria-label="Beats per bar"
            value={numerator}
            onChange={(event) => {
              void updateTransport({
                timeSignature: { numerator: Number(event.target.value), denominator },
              });
            }}
            className="rounded-md bg-surface px-2 py-1"
          >
            {numerators.map((value) => (
              <option key={value} value={value}>
                {value}
              </option>
            ))}
          </select>
          <span aria-hidden="true">/</span>
          <select
            aria-label="Beat unit"
            value={denominator}
            onChange={(event) => {
              void updateTransport({
                timeSignature: { numerator, denominator: Number(event.target.value) },
              });
            }}
            className="rounded-md bg-surface px-2 py-1"
          >
            {transportLimits.denominators.map((value) => (
              <option key={value} value={value}>
                {value}
              </option>
            ))}
          </select>
        </div>
      </div>

      <div className="flex flex-wrap items-center gap-6">
        <Toggle
          label="Loop"
          checked={transport.loop}
          onChange={(loop) => {
            void updateTransport({ loop });
          }}
        />
        <Toggle
          label="Metronome"
          checked={transport.metronome}
          onChange={(metronome) => {
            void updateTransport({ metronome });
          }}
        />
        <Toggle
          label="Count-in"
          checked={transport.countIn}
          onChange={(countIn) => {
            void updateTransport({ countIn });
          }}
        />
        <VolumeSlider
          label="Groove volume"
          volume={transport.grooveVolume}
          onChange={(grooveVolume) => {
            void updateTransport({ grooveVolume });
          }}
        />
        <VolumeSlider
          label="Metronome volume"
          volume={transport.metronomeVolume}
          onChange={(metronomeVolume) => {
            void updateTransport({ metronomeVolume });
          }}
        />
      </div>

      <div className="flex flex-wrap items-center gap-6">
        <VolumeSlider
          label="Humanize timing"
          volume={transport.humanizeTiming}
          onChange={(humanizeTiming) => {
            void updateTransport({ humanizeTiming });
          }}
        />
        <VolumeSlider
          label="Humanize velocity"
          volume={transport.humanizeVelocity}
          onChange={(humanizeVelocity) => {
            void updateTransport({ humanizeVelocity });
          }}
        />
      </div>

      <p className="text-sm text-ink-muted">Space starts and stops playback.</p>

      {error !== null && (
        <p role="alert" className="text-danger">
          {error}
        </p>
      )}
    </section>
  );
}
