import type { StateCreator } from 'zustand';
import type { KitState } from '../bridge/messages';
import type { AppState } from './appStore';

export interface KitSlice {
  /** Mirror of the engine's kit state. */
  kit: KitState;
  /** The last failed kit or pad action (dialog, pad hit, audio settings), if any. */
  kitActionError: string | null;
  kitStateReceived: (state: KitState) => void;
  kitActionFailed: (error: string) => void;
  kitActionSucceeded: () => void;
}

export const noKit: KitState = {
  status: 'idle',
  kitName: '',
  progress: 0,
  availableNotes: [],
  warnings: [],
  error: '',
};

export const createKitSlice: StateCreator<AppState, [], [], KitSlice> = (set) => ({
  kit: noKit,
  kitActionError: null,
  kitStateReceived: (state) => {
    set({ kit: state });
  },
  kitActionFailed: (error) => {
    set({ kitActionError: error });
  },
  kitActionSucceeded: () => {
    set({ kitActionError: null });
  },
});
