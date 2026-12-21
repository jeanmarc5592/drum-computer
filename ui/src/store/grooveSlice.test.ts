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

describe('groove slice and the editor pattern', () => {
  const loaded: GrooveState = {
    status: 'ready',
    name: 'Rock 1',
    bars: 1,
    notes: [36],
    warnings: [],
    error: '',
    hits: [{ tick: 0, note: 36, velocity: 100 }],
    lengthInTicks: 3840,
    timeSignature: { numerator: 4, denominator: 4 },
    edited: false,
  };

  it('puts a loaded groove into the editor', () => {
    useAppStore.getState().grooveStateReceived(loaded);
    expect(useAppStore.getState().pattern).toEqual({
      name: 'Rock 1',
      hits: loaded.hits,
      lengthInTicks: 3840,
      timeSignature: { numerator: 4, denominator: 4 },
    });
    expect(useAppStore.getState().patternEdited).toBe(false);
  });

  it('treats a groove state with the same hits as a save confirmation', () => {
    useAppStore.getState().grooveStateReceived(loaded);
    useAppStore.getState().patternChanged({ ...loaded, name: 'Rock 1', hits: [] });
    useAppStore.getState().grooveStateReceived({ ...loaded, name: 'Mine', hits: [] });

    expect(useAppStore.getState().pattern?.name).toBe('Mine');
    expect(useAppStore.getState().patternEdited).toBe(false);
    expect(useAppStore.getState().undoStack).toHaveLength(1);
  });

  it('keeps the editor pattern when a load fails', () => {
    useAppStore.getState().grooveStateReceived(loaded);
    useAppStore.getState().grooveStateReceived({ ...loaded, status: 'error', hits: [] });
    expect(useAppStore.getState().pattern?.hits).toEqual(loaded.hits);
  });
});
