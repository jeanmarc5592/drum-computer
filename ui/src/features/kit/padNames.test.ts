import { describe, expect, it } from 'vitest';
import { mixerChannelNames, type PadSampleState } from '../../bridge/messages';
import { gmPads } from './gmPads';
import {
  channelDisplayName,
  channelPadNotes,
  maxPadNameLength,
  normalizePadName,
  padDisplayName,
  withPadName,
} from './padNames';

const kick = { name: 'Kick', note: 36 };
const kickSample: PadSampleState = {
  note: 36,
  name: 'big kick',
  status: 'ready',
  path: '/samples/big kick.wav',
  error: '',
};

describe('pad names', () => {
  it('shows the GM name, then the sample name, then the own name', () => {
    expect(padDisplayName(kick, {}, [])).toBe('Kick');
    expect(padDisplayName(kick, {}, [kickSample])).toBe('big kick');
    expect(padDisplayName(kick, { 36: 'Main kick' }, [kickSample])).toBe('Main kick');
  });

  it('trims a typed name, shortens it and treats an empty one as no name', () => {
    expect(normalizePadName('  Main   kick ')).toBe('Main kick');
    expect(normalizePadName('   ')).toBeNull();
    expect(normalizePadName('x'.repeat(60))).toHaveLength(maxPadNameLength);
  });

  it('sets and removes a pad name without changing the others', () => {
    const names = withPadName({ 38: 'Snare' }, 36, 'Kick A');
    expect(names).toEqual({ 36: 'Kick A', 38: 'Snare' });
    expect(withPadName(names, 36, null)).toEqual({ 38: 'Snare' });
  });
});

describe('channel names', () => {
  it('names each channel after a GM pad', () => {
    expect(channelPadNotes).toHaveLength(mixerChannelNames.length);
    for (const note of channelPadNotes) expect(gmPads.some((pad) => pad.note === note)).toBe(true);
  });

  it('keeps the kit piece name until the pad has a name of its own', () => {
    expect(channelDisplayName(2, {}, [])).toBe('Hi-hat');
    expect(channelDisplayName(2, { 42: 'Zildjian hats' }, [])).toBe('Zildjian hats');
    expect(channelDisplayName(2, { 46: 'Open' }, [])).toBe('Hi-hat');
    expect(channelDisplayName(0, {}, [kickSample])).toBe('big kick');
    expect(channelDisplayName(0, {}, [])).toBe('Kick');
  });
});
