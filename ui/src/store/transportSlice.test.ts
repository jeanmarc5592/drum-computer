import { describe, expect, it } from 'vitest';
import { useAppStore } from './appStore';
import { defaultTransport, stoppedPlayhead } from './transportSlice';

describe('transport slice', () => {
  it('starts with the engine defaults, stopped', () => {
    expect(useAppStore.getState().transport).toEqual(defaultTransport);
    expect(useAppStore.getState().playhead).toEqual(stoppedPlayhead);
    expect(useAppStore.getState().transportActionError).toBeNull();
  });

  it('stores the transport state and the playhead', () => {
    useAppStore.getState().transportStateReceived({ ...defaultTransport, playing: true, bpm: 90 });
    useAppStore
      .getState()
      .playheadReceived({ playing: true, countingIn: false, bar: 1, beat: 3, tick: 0 });
    expect(useAppStore.getState().transport.bpm).toBe(90);
    expect(useAppStore.getState().playhead.beat).toBe(3);
  });

  it('records and clears an action error', () => {
    useAppStore.getState().transportActionFailed('queue full');
    expect(useAppStore.getState().transportActionError).toBe('queue full');
    useAppStore.getState().transportActionSucceeded();
    expect(useAppStore.getState().transportActionError).toBeNull();
  });
});
