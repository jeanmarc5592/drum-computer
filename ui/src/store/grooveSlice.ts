import type { StateCreator } from 'zustand';
import type { GrooveState } from '../bridge/messages';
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

export const createGrooveSlice: StateCreator<AppState, [], [], GrooveSlice> = (set) => ({
  groove: noGroove,
  grooveActionError: null,
  grooveStateReceived: (state) => {
    set({ groove: state });
  },
  grooveActionFailed: (error) => {
    set({ grooveActionError: error });
  },
  grooveActionSucceeded: () => {
    set({ grooveActionError: null });
  },
});
