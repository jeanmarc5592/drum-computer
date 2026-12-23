import type { StateCreator } from 'zustand';
import type { GrooveState, Pattern } from '../bridge/messages';
import type { AppState } from './appStore';

export interface GrooveSlice {
  /** Mirror of the engine's groove state. */
  groove: GrooveState;
  /** The last failed groove action (the file dialog), if any. */
  grooveActionError: string | null;
  grooveStateReceived: (state: GrooveState) => void;
  grooveActionFailed: (error: string) => void;
  grooveActionSucceeded: () => void;
}

export const noGroove: GrooveState = {
  status: 'idle',
  name: '',
  bars: 0,
  notes: [],
  warnings: [],
  error: '',
  hits: [],
  lengthInTicks: 0,
  timeSignature: { numerator: 4, denominator: 4 },
  edited: false,
};

function patternOf(state: GrooveState): Pattern {
  return {
    name: state.name,
    hits: state.hits,
    lengthInTicks: state.lengthInTicks,
    timeSignature: state.timeSignature,
  };
}

function sameContent(a: Pattern, b: Pattern): boolean {
  return (
    a.lengthInTicks === b.lengthInTicks &&
    a.timeSignature.numerator === b.timeSignature.numerator &&
    a.timeSignature.denominator === b.timeSignature.denominator &&
    a.hits.length === b.hits.length &&
    a.hits.every((hit, index) => {
      const other = b.hits[index];
      return other?.tick === hit.tick && other.note === hit.note && other.velocity === hit.velocity;
    })
  );
}

export const createGrooveSlice: StateCreator<AppState, [], [], GrooveSlice> = (set, get) => ({
  groove: noGroove,
  grooveActionError: null,
  grooveStateReceived: (state) => {
    set({ groove: state });
    if (state.status !== 'ready') return;

    // A save confirms the pattern the editor already shows: keep its undo history.
    const current = get().pattern;
    const incoming = patternOf(state);
    if (!state.edited && current !== null && sameContent(current, incoming)) {
      get().patternSaved(state.name);
    } else {
      // A groove loaded from a file or the library replaces an open clip in the editor; the
      // clip keeps its last edit (docs/PLAN_M5.md).
      if (get().openClipId !== null) {
        get().clipOpened(null);
        get().looseEditorStashed(null);
      }
      get().patternLoaded(incoming, state.edited);
    }
  },
  grooveActionFailed: (error) => {
    set({ grooveActionError: error });
  },
  grooveActionSucceeded: () => {
    set({ grooveActionError: null });
  },
});
