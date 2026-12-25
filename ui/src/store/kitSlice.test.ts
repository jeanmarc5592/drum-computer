import { describe, expect, it } from 'vitest';
import type { KitState } from '../bridge/messages';
import { useAppStore } from './appStore';

const loading: KitState = {
  status: 'loading',
  kitName: 'Rock Kit',
  progress: 0.4,
  availableNotes: [],
  warnings: [],
  error: '',
  padSamples: [],
};

describe('kit slice', () => {
  it('starts without a kit and without an action error', () => {
    const state = useAppStore.getState();
    expect(state.kit.status).toBe('idle');
    expect(state.kit.availableNotes).toEqual([]);
    expect(state.kitActionError).toBeNull();
  });

  it('mirrors the kit state sent by the engine', () => {
    useAppStore.getState().kitStateReceived(loading);
    expect(useAppStore.getState().kit).toEqual(loading);
  });

  it('records and clears action errors', () => {
    useAppStore.getState().kitActionFailed('no engine');
    expect(useAppStore.getState().kitActionError).toBe('no engine');
    useAppStore.getState().kitActionSucceeded();
    expect(useAppStore.getState().kitActionError).toBeNull();
  });
});
