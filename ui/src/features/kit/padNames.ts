// The names of the pads and the mixer channels (docs/PLAN_M7.md): the user's own name, else
// the name of the pad's sample, else the General MIDI name.

import { mixerChannelNames, type PadSampleState } from '../../bridge/messages';
import type { GmPad } from './gmPads';

/** The user's own pad names by note. */
export type PadNames = Readonly<Partial<Record<number, string>>>;

export const maxPadNameLength = 40;

/** The pad of each mixer channel, in the order of mixerChannelNames. The hi-hat channel takes
    its name from the closed hi-hat. */
export const channelPadNotes: readonly number[] = [36, 38, 42, 48, 45, 43, 49, 57, 51, 52];

/** A name as the user typed it: spaces trimmed and shortened to maxPadNameLength; null when
    nothing is left, which means "no own name". */
export function normalizePadName(text: string): string | null {
  const name = text.trim().replace(/\s+/g, ' ').slice(0, maxPadNameLength).trim();
  return name === '' ? null : name;
}

/** The name the user gave the pad, or its sample's name. */
function ownName(
  note: number,
  names: PadNames,
  samples: readonly PadSampleState[],
): string | undefined {
  return names[note] ?? samples.find((sample) => sample.note === note)?.name;
}

export function padDisplayName(
  pad: GmPad,
  names: PadNames,
  samples: readonly PadSampleState[],
): string {
  return ownName(pad.note, names, samples) ?? pad.name;
}

/** A channel keeps its kit piece name (such as "Hi-hat") until its pad gets a name of its own. */
export function channelDisplayName(
  index: number,
  names: PadNames,
  samples: readonly PadSampleState[],
): string {
  const note = channelPadNotes[index];
  const own = note === undefined ? undefined : ownName(note, names, samples);
  return own ?? mixerChannelNames[index] ?? '';
}

/** The names with the pad's name set, or removed for null. */
export function withPadName(names: PadNames, note: number, name: string | null): PadNames {
  const others = Object.fromEntries(
    Object.entries(names).filter(([key]) => Number(key) !== note),
  ) as Partial<Record<number, string>>;
  return name === null ? others : { ...others, [note]: name };
}
