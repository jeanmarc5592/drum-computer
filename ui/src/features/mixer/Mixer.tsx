import { editMixer, resetMixer } from '../../bridge/engine';
import { mixerChannelNames } from '../../bridge/messages';
import { Button } from '../../components/ui/Button';
import { useAppStore } from '../../store/appStore';
import { ChannelStrip } from './ChannelStrip';
import { MasterStrip } from './MasterStrip';
import { channelDisplayName, channelPadNotes, normalizePadName } from '../kit/padNames';
import { gainReductionDb, meterLevel, updateChannel } from './mixerModel';

/** The Mixer tab (docs/PLAN_M6.md, the agreed draft): one strip per kit piece and the master. */
export function Mixer() {
  const mixer = useAppStore((state) => state.mixer);
  const meters = useAppStore((state) => state.meters);
  const playSource = useAppStore((state) => state.playSource);
  const syncError = useAppStore((state) => state.mixerSyncError);
  const anySolo = mixer.channels.some((channel) => channel.solo);
  const padNames = useAppStore((state) => state.padNames);
  const padSamples = useAppStore((state) => state.kit.padSamples);
  const padRenamed = useAppStore((state) => state.padRenamed);

  return (
    <div className="flex h-full min-h-0 flex-col">
      <div className="flex shrink-0 items-center gap-3 px-5 pt-3">
        <span className="text-xs text-ink-muted">
          Plays: {playSource === 'song' ? 'Song' : 'Pattern'}
        </span>
        {syncError !== null && (
          <span role="alert" className="text-xs text-danger">
            {syncError}
          </span>
        )}
        <div className="flex-1" />
        <Button onClick={resetMixer}>Reset mixer</Button>
      </div>
      <div className="flex min-h-0 flex-1 gap-2.5 overflow-x-auto p-5">
        {mixerChannelNames.map((pieceName, index) => {
          const channel = mixer.channels[index];
          const note = channelPadNotes[index];
          if (channel === undefined || note === undefined) return null;
          // A channel carries the name of its pad (the closed hi-hat for the hi-hat channel).
          const name = channelDisplayName(index, padNames, padSamples);
          return (
            <ChannelStrip
              key={pieceName}
              name={name}
              menuItems={[
                {
                  label: 'Rename…',
                  rename: {
                    title: `Rename ${name}`,
                    value: name,
                    canReset: padNames[note] !== undefined,
                    onSave: (text) => {
                      padRenamed(note, text === null ? null : normalizePadName(text));
                    },
                  },
                },
              ]}
              channel={channel}
              silencedBySolo={anySolo && !channel.solo}
              level={meterLevel(meters?.channels[index] ?? 0)}
              onChange={(change) => {
                editMixer((current) => updateChannel(current, index, change));
              }}
            />
          );
        })}
        <MasterStrip
          gainDb={mixer.masterGainDb}
          limiter={mixer.limiter}
          level={meterLevel(meters?.master ?? 0)}
          reductionDb={gainReductionDb(meters?.limiterGain ?? 1)}
          onGainChange={(masterGainDb) => {
            editMixer((current) => ({ ...current, masterGainDb }));
          }}
          onLimiterChange={(limiter) => {
            editMixer((current) => ({ ...current, limiter }));
          }}
        />
      </div>
    </div>
  );
}
