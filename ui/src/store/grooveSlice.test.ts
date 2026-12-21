import { describe, expect, it } from 'vitest';
import type { GrooveState } from '../bridge/messages';
import { useAppStore } from './appStore';
import { noGroove } from './grooveSlice';

describe('groove slice', () => {
  it('starts without a groove or an error', () => {
    expect(useAppStore.getState().groove).toEqual(noGroove);
    expect(useAppStore.getState().grooveActionError).toBeNull();
  });

  it('stores the groove state from the engine', () => {
    const state: GrooveState = {
      status: 'ready',
      name: 'Rock 1',
      bars: 2,
      notes: [36],
      warnings: [],
      error: '',
      hits: [{ tick: 0, note: 36, velocity: 100 }],
      lengthInTicks: 7680,
      timeSignature: { numerator: 4, denominator: 4 },
      edited: false,
    };
    useAppStore.getState().grooveStateReceived(state);
    expect(useAppStore.getState().groove).toEqual(state);
  });

  it('records and clears an action error', () => {
    useAppStore.getState().grooveActionFailed('busy');
    expect(useAppStore.getState().grooveActionError).toBe('busy');
    useAppStore.getState().grooveActionSucceeded();
    expect(useAppStore.getState().grooveActionError).toBeNull();
  });
});
