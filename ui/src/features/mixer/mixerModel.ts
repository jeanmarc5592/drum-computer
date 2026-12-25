import {
  mixerChannelNames,
  mixerLimits,
  type EngineMixer,
  type MixerChannelSettings,
} from '../../bridge/messages';

/** A fresh mixer (docs/PLAN_M6.md): every fader at 0 dB, centred, the limiter on. */
export function defaultMixer(): EngineMixer {
  return {
    channels: mixerChannelNames.map(() => ({ gainDb: 0, pan: 0, mute: false, solo: false })),
    masterGainDb: 0,
    limiter: true,
  };
}

/** Changes one channel; returns the same mixer when nothing changes. */
export function updateChannel(
  mixer: EngineMixer,
  index: number,
  change: Partial<MixerChannelSettings>,
): EngineMixer {
  const channel = mixer.channels[index];
  if (channel === undefined) return mixer;
  const next = { ...channel, ...change };
  if (
    next.gainDb === channel.gainDb &&
    next.pan === channel.pan &&
    next.mute === channel.mute &&
    next.solo === channel.solo
  )
    return mixer;
  return { ...mixer, channels: mixer.channels.map((old, i) => (i === index ? next : old)) };
}

export function clampDb(db: number): number {
  return Math.min(mixerLimits.maxDb, Math.max(mixerLimits.minDb, db));
}

export function clampPan(pan: number): number {
  return Math.min(mixerLimits.maxPan, Math.max(-mixerLimits.maxPan, Math.round(pan)));
}

/** Fader travel (docs/PLAN_M6.md, the agreed draft): dB against the height from the bottom
    (0) to the top (1). More room near 0 dB, where mixing happens. */
const faderMarks: readonly (readonly [db: number, position: number])[] = [
  [mixerLimits.maxDb, 1],
  [0, 0.82],
  [-6, 0.68],
  [-12, 0.55],
  [-24, 0.37],
  [-48, 0.15],
  [mixerLimits.minDb, 0],
];

/** The scale beside the master fader. */
export const faderScale = faderMarks.map(([db, position]) => ({ db, position }));

export function faderPosition(db: number): number {
  const clamped = clampDb(db);
  for (let i = 1; i < faderMarks.length; i++) {
    const [highDb, highPosition] = faderMarks[i - 1] ?? [0, 0];
    const [lowDb, lowPosition] = faderMarks[i] ?? [0, 0];
    if (clamped >= lowDb)
      return lowPosition + ((clamped - lowDb) / (highDb - lowDb)) * (highPosition - lowPosition);
  }
  return 0;
}

/** The dB at a fader position, rounded to 0.1 dB. */
export function faderDb(position: number): number {
  const clamped = Math.min(1, Math.max(0, position));
  for (let i = 1; i < faderMarks.length; i++) {
    const [highDb, highPosition] = faderMarks[i - 1] ?? [0, 0];
    const [lowDb, lowPosition] = faderMarks[i] ?? [0, 0];
    if (clamped >= lowPosition) {
      const db =
        lowDb + ((clamped - lowPosition) / (highPosition - lowPosition)) * (highDb - lowDb);
      return Math.round(db * 10) / 10;
    }
  }
  return mixerLimits.minDb;
}

/** "−∞", "0.0 dB", "+3.5 dB" or "−12.0 dB", with a real minus sign. */
export function formatDb(db: number): string {
  if (db <= mixerLimits.minDb) return '−∞';
  const rounded = Math.round(db * 10) / 10;
  const sign = rounded > 0 ? '+' : rounded < 0 ? '−' : '';
  return `${sign}${Math.abs(rounded).toFixed(1)} dB`;
}

/** "C", "L30" or "R100". */
export function formatPan(pan: number): string {
  if (pan === 0) return 'C';
  return `${pan < 0 ? 'L' : 'R'}${String(Math.abs(pan))}`;
}

/** The meters show −60 to 0 dBFS. */
export const meterFloorDb = -60;

/** How much of a meter a linear peak lights, from 0 to 1. */
export function meterLevel(peak: number): number {
  if (!(peak > 0)) return 0;
  const db = 20 * Math.log10(peak);
  return Math.min(1, Math.max(0, (db - meterFloorDb) / -meterFloorDb));
}

/** The limiter's gain reduction in dB (0 or positive) from its smallest gain. */
export function gainReductionDb(limiterGain: number): number {
  if (!(limiterGain > 0) || limiterGain >= 1) return 0;
  return -20 * Math.log10(limiterGain);
}
