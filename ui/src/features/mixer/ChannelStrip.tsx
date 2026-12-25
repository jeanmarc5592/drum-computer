import type { MixerChannelSettings } from '../../bridge/messages';
import { Knob } from '../../components/ui/Knob';
import { OptionsMenu, type OptionsMenuItem } from '../../components/ui/OptionsMenu';
import { cn } from '../../lib/cn';
import { Fader } from './Fader';
import { Meter } from './Meter';
import { formatDb, formatPan } from './mixerModel';

interface ChannelStripProps {
  name: string;
  channel: MixerChannelSettings;
  /** Another channel has solo, so this one is silent. */
  silencedBySolo: boolean;
  /** How much of the meter is lit, from 0 to 1. */
  level: number;
  onChange: (change: Partial<MixerChannelSettings>) => void;
  /** The items of the channel's ⋯ menu (docs/PLAN_M7.md). */
  menuItems: readonly OptionsMenuItem[];
}

const toggleClass =
  'flex h-7 w-9 items-center justify-center rounded-md border text-[11px] font-bold focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-accent';

/** One kit piece in the mixer (docs/BRAND.md): pan, mute, solo, meter, fader and level. */
export function ChannelStrip({
  name,
  channel,
  silencedBySolo,
  level,
  onChange,
  menuItems,
}: ChannelStripProps) {
  const silent = channel.mute || silencedBySolo;
  return (
    <section
      aria-label={name}
      className={cn(
        'relative flex w-[92px] shrink-0 flex-col items-center gap-2.5 rounded-lg border border-line bg-panel px-2 py-3',
        silent && 'opacity-70',
      )}
    >
      {/* Two lines for the name, so long pad names fit and every strip lines up. */}
      <h3
        className="line-clamp-2 min-h-[2lh] w-full px-3.5 text-center text-xs leading-tight font-semibold break-words"
        title={name}
      >
        {name}
      </h3>
      <OptionsMenu
        buttonLabel="Channel options"
        menuLabel={`${name} channel`}
        items={menuItems}
        buttonClassName="absolute top-1.5 right-1"
      />
      <Knob
        label={`${name} pan`}
        caption={formatPan(channel.pan)}
        value={channel.pan}
        min={-100}
        max={100}
        step={1}
        defaultValue={0}
        bipolar
        formatValue={formatPan}
        onChange={(pan) => {
          onChange({ pan });
        }}
      />
      <div className="flex gap-1">
        <button
          type="button"
          aria-label={`Mute ${name}`}
          aria-pressed={channel.mute}
          onClick={() => {
            onChange({ mute: !channel.mute });
          }}
          className={cn(
            toggleClass,
            channel.mute
              ? 'border-accent bg-accent text-on-accent'
              : 'border-line-strong bg-surface-raised text-ink hover:border-ink-faint',
          )}
        >
          M
        </button>
        <button
          type="button"
          aria-label={`Solo ${name}`}
          aria-pressed={channel.solo}
          onClick={() => {
            onChange({ solo: !channel.solo });
          }}
          className={cn(
            toggleClass,
            channel.solo
              ? 'border-led-soft bg-led-soft text-on-accent'
              : 'border-line-strong bg-surface-raised text-ink hover:border-ink-faint',
          )}
        >
          S
        </button>
      </div>
      <div className="flex min-h-0 flex-1 items-stretch gap-2.5 py-1.5">
        <Meter level={silent ? 0 : level} />
        <Fader
          label={`${name} level`}
          gainDb={channel.gainDb}
          onChange={(gainDb) => {
            onChange({ gainDb });
          }}
        />
      </div>
      <span className="font-mono text-xs text-ink-soft">{formatDb(channel.gainDb)}</span>
    </section>
  );
}
