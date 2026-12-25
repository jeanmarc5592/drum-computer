import { describe, expect, it } from 'vitest';
import { mixerLimits } from '../../bridge/messages';
import {
  defaultMixer,
  faderDb,
  faderPosition,
  formatDb,
  formatPan,
  gainReductionDb,
  meterLevel,
  updateChannel,
} from './mixerModel';

describe('defaultMixer', () => {
  it('has ten neutral channels, the master at 0 dB and the limiter on', () => {
    const mixer = defaultMixer();
    expect(mixer.channels).toHaveLength(10);
    expect(mixer.channels.every((c) => c.gainDb === 0 && c.pan === 0 && !c.mute && !c.solo)).toBe(
      true,
    );
    expect(mixer.masterGainDb).toBe(0);
    expect(mixer.limiter).toBe(true);
  });
});

describe('updateChannel', () => {
  it('changes one channel and keeps the rest', () => {
    const mixer = defaultMixer();
    const next = updateChannel(mixer, 2, { mute: true });
    expect(next.channels[2]?.mute).toBe(true);
    expect(next.channels[1]).toBe(mixer.channels[1]);
  });

  it('returns the same mixer when nothing changes or the channel does not exist', () => {
    const mixer = defaultMixer();
    expect(updateChannel(mixer, 0, { gainDb: 0 })).toBe(mixer);
    expect(updateChannel(mixer, 10, { mute: true })).toBe(mixer);
  });
});

describe('the fader scale', () => {
  it('puts +6 dB at the top, 0 dB at 0.82 and silence at the bottom', () => {
    expect(faderPosition(mixerLimits.maxDb)).toBe(1);
    expect(faderPosition(0)).toBeCloseTo(0.82);
    expect(faderPosition(mixerLimits.minDb)).toBe(0);
    expect(faderPosition(-500)).toBe(0);
  });

  it('turns positions back into dB', () => {
    for (const db of [6, 3, 0, -6, -10, -24, -48, -70]) expect(faderDb(faderPosition(db))).toBe(db);
    expect(faderDb(0)).toBe(mixerLimits.minDb);
    expect(faderDb(1.5)).toBe(mixerLimits.maxDb);
  });
});

describe('formatting', () => {
  it('writes dB with a real minus sign and −∞ for silence', () => {
    expect(formatDb(0)).toBe('0.0 dB');
    expect(formatDb(3.5)).toBe('+3.5 dB');
    expect(formatDb(-12)).toBe('−12.0 dB');
    expect(formatDb(mixerLimits.minDb)).toBe('−∞');
  });

  it('writes pan as C, L or R', () => {
    expect(formatPan(0)).toBe('C');
    expect(formatPan(-30)).toBe('L30');
    expect(formatPan(100)).toBe('R100');
  });
});

describe('meters', () => {
  it('maps −60 to 0 dBFS onto the meter', () => {
    expect(meterLevel(0)).toBe(0);
    expect(meterLevel(1)).toBe(1);
    expect(meterLevel(2)).toBe(1);
    expect(meterLevel(0.001)).toBe(0);
    expect(meterLevel(Math.pow(10, -30 / 20))).toBeCloseTo(0.5);
  });

  it('turns the limiter gain into a gain reduction', () => {
    expect(gainReductionDb(1)).toBe(0);
    expect(gainReductionDb(0.5)).toBeCloseTo(6.02, 2);
  });
});
