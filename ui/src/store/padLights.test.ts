import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest';
import { useAppStore } from './appStore';
import { padLightMs } from './kitSlice';

beforeEach(() => {
  vi.useFakeTimers();
});

afterEach(() => {
  vi.useRealTimers();
});

describe('pad lights', () => {
  it('lights the pads of the played hits for 120 ms', () => {
    useAppStore.getState().playheadReceived({
      playing: true,
      countingIn: false,
      bar: 0,
      beat: 0,
      tick: 0,
      hits: [
        { note: 36, velocity: 127 },
        { note: 42, velocity: 40 },
      ],
    });
    expect(useAppStore.getState().padLights).toEqual({ 36: 127, 42: 40 });

    vi.advanceTimersByTime(padLightMs);
    expect(useAppStore.getState().padLights).toEqual({});
  });

  it('keeps a pad lit after a newer hit, until that one is over', () => {
    useAppStore.getState().padsHit([{ note: 38, velocity: 100 }]);
    vi.advanceTimersByTime(100);
    useAppStore.getState().padsHit([{ note: 38, velocity: 60 }]);
    vi.advanceTimersByTime(30);
    expect(useAppStore.getState().padLights).toEqual({ 38: 60 });
    vi.advanceTimersByTime(90);
    expect(useAppStore.getState().padLights).toEqual({});
  });

  it('ignores playhead events without hits', () => {
    useAppStore
      .getState()
      .playheadReceived({ playing: true, countingIn: false, bar: 0, beat: 0, tick: 0 });
    expect(useAppStore.getState().padLights).toEqual({});
  });
});
