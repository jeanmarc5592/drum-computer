import { choosePadSample, clearPadSample } from '../../bridge/engine';
import type { PadSampleState } from '../../bridge/messages';
import { OptionsMenu } from '../../components/ui/OptionsMenu';
import { cn } from '../../lib/cn';
import { useAppStore } from '../../store/appStore';
import type { GmPad } from './gmPads';
import { normalizePadName } from './padNames';

interface PadSoundMenuProps {
  pad: GmPad;
  /** The name the pad shows (docs/PLAN_M7.md). */
  displayName: string;
  /** The user gave the pad a name of its own. */
  renamed: boolean;
  sample: PadSampleState | undefined;
  /** Keeps the button visible without hover or focus: the pad has a sample or no sound. */
  prominent: boolean;
}

/** The small button in a pad's corner and its menu: load a sample onto the pad, take it off so
    the kit's sound plays again, or rename the pad (docs/PLAN_M7.md). */
export function PadSoundMenu({ pad, displayName, renamed, sample, prominent }: PadSoundMenuProps) {
  const sampleLabel =
    sample === undefined
      ? 'Load sample…'
      : sample.status === 'missing'
        ? 'Find sample…'
        : 'Replace sample…';

  return (
    <OptionsMenu
      buttonLabel="Sound options"
      menuLabel={`${displayName} sound`}
      buttonClassName={cn(
        'absolute top-1 right-1 z-10 group-hover:opacity-100 focus-visible:opacity-100',
        prominent ? 'opacity-100' : 'opacity-0 aria-expanded:opacity-100',
      )}
      items={[
        { label: sampleLabel, run: () => choosePadSample(pad.note) },
        ...(sample === undefined
          ? []
          : [{ label: 'Back to kit sound', run: () => clearPadSample(pad.note) }]),
        {
          label: 'Rename…',
          rename: {
            title: `Rename ${displayName}`,
            value: displayName,
            canReset: renamed,
            onSave: (text) => {
              useAppStore
                .getState()
                .padRenamed(pad.note, text === null ? null : normalizePadName(text));
            },
          },
        },
      ]}
    />
  );
}
