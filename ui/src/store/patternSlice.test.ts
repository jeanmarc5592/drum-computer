import { describe, expect, it } from 'vitest';
import type { Pattern } from '../bridge/messages';
import { useAppStore } from './appStore';
import { maxUndoSteps } from './patternSlice';

function pattern(note: number): Pattern {
  return {
    name: 'Test',
    hits: [{ tick: 0, note, velocity: 100 }],
    lengthInTicks: 3840,
    timeSignature: { numerator: 4, denominator: 4 },
  };
}

describe('pattern slice', () => {
  it('starts without a pattern, at 1/16', () => {
    const state = useAppStore.getState();
    expect(state.pattern).toBeNull();
    expect(state.patternEdited).toBe(false);
    expect(state.resolutionTicks).toBe(240);
  });

  it('records edits and undoes and redoes them', () => {
    const store = useAppStore.getState();
    store.patternLoaded(pattern(36), false);
    store.patternChanged(pattern(38));
    store.patternChanged(pattern(42));
    expect(useAppStore.getState().patternEdited).toBe(true);

    useAppStore.getState().undo();
    expect(useAppStore.getState().pattern).toEqual(pattern(38));
    useAppStore.getState().undo();
    expect(useAppStore.getState().pattern).toEqual(pattern(36));
    useAppStore.getState().undo(); // nothing left
    expect(useAppStore.getState().pattern).toEqual(pattern(36));

    useAppStore.getState().redo();
    useAppStore.getState().redo();
    expect(useAppStore.getState().pattern).toEqual(pattern(42));
  });

  it('drops the redo steps after a new edit', () => {
    const store = useAppStore.getState();
    store.patternLoaded(pattern(36), false);
    store.patternChanged(pattern(38));
    useAppStore.getState().undo();
    useAppStore.getState().patternChanged(pattern(42));
    useAppStore.getState().redo();
    expect(useAppStore.getState().pattern).toEqual(pattern(42));
  });

  it(`keeps at most ${String(maxUndoSteps)} undo steps`, () => {
    useAppStore.getState().patternLoaded(pattern(0), false);
    for (let note = 1; note <= maxUndoSteps + 10; note += 1) {
      useAppStore.getState().patternChanged(pattern(note));
    }
    expect(useAppStore.getState().undoStack).toHaveLength(maxUndoSteps);
  });

  it('clears the history when a pattern loads', () => {
    useAppStore.getState().patternLoaded(pattern(36), false);
    useAppStore.getState().patternChanged(pattern(38));
    useAppStore.getState().patternLoaded(pattern(42), false);
    expect(useAppStore.getState().undoStack).toEqual([]);
    expect(useAppStore.getState().patternEdited).toBe(false);
  });

  it('marks the pattern saved under its new name', () => {
    useAppStore.getState().patternLoaded(pattern(36), false);
    useAppStore.getState().patternChanged(pattern(38));
    useAppStore.getState().patternSaved('Mine');
    expect(useAppStore.getState().pattern?.name).toBe('Mine');
    expect(useAppStore.getState().patternEdited).toBe(false);
    expect(useAppStore.getState().undoStack).toHaveLength(1); // saving keeps the history
  });

  it('ignores edits without a pattern', () => {
    useAppStore.getState().patternChanged(pattern(36));
    expect(useAppStore.getState().pattern).toBeNull();
  });

  it('gives edits of one group a single undo step', () => {
    useAppStore.getState().patternLoaded(pattern(36), false);
    useAppStore.getState().patternChanged(pattern(38));
    useAppStore.getState().patternChanged(pattern(40), { group: 'drag 1' });
    useAppStore.getState().patternChanged(pattern(42), { group: 'drag 1' });
    useAppStore.getState().patternChanged(pattern(44), { group: 'drag 2' });
    expect(useAppStore.getState().undoStack).toEqual([pattern(36), pattern(38), pattern(42)]);

    useAppStore.getState().undo();
    useAppStore.getState().undo();
    expect(useAppStore.getState().pattern).toEqual(pattern(38));
  });
});
