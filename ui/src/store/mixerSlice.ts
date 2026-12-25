import type { StateCreator } from 'zustand';
import type { EngineMixer, Meters } from '../bridge/messages';
import { defaultMixer } from '../features/mixer/mixerModel';
import type { AppState } from './appStore';

export interface MixerSlice {
  /** The mixer; the UI owns it and sends it to the engine (docs/PLAN_M6.md). Its changes are
      not part of the song's or the pattern's undo history. */
  mixer: EngineMixer;
  /** The peaks of the last meters event, or null before the first. */
  meters: Meters | null;
  /** The groove library folds into a rail in the Mixer tab; true while the user unfolds it. */
  mixerLibraryOpen: boolean;
  /** The last failed attempt to send the mixer, if any. */
  mixerSyncError: string | null;
  mixerChanged: (mixer: EngineMixer) => void;
  metersReceived: (meters: Meters) => void;
  mixerLibraryToggled: () => void;
  mixerSyncFailed: (error: string) => void;
  mixerSyncSucceeded: () => void;
}

export const createMixerSlice: StateCreator<AppState, [], [], MixerSlice> = (set, get) => ({
  mixer: defaultMixer(),
  meters: null,
  mixerLibraryOpen: false,
  mixerSyncError: null,
  mixerChanged: (mixer) => {
    set({ mixer });
  },
  metersReceived: (meters) => {
    set({ meters });
  },
  mixerLibraryToggled: () => {
    set({ mixerLibraryOpen: !get().mixerLibraryOpen });
  },
  mixerSyncFailed: (error) => {
    set({ mixerSyncError: error });
  },
  mixerSyncSucceeded: () => {
    set({ mixerSyncError: null });
  },
});
