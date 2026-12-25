import type { StateCreator } from 'zustand';
import type { KitState, PlayedHit } from '../bridge/messages';
import type { AppState } from './appStore';

export interface KitSlice {
  /** Mirror of the engine's kit state. */
  kit: KitState;
  /** The last failed kit or pad action (dialog, pad hit, audio settings), if any. */
  kitActionError: string | null;
  kitStateReceived: (state: KitState) => void;
  kitActionFailed: (error: string) => void;
  kitActionSucceeded: () => void;
  /** Velocity by note of the pads that are lit right now (docs/PLAN_M5.md). */
  padLights: Partial<Record<number, number>>;
  /** Lights the pads of the hits for padLightMs. */
  padsHit: (hits: readonly PlayedHit[]) => void;
}

/** How long a pad stays lit after a hit. */
export const padLightMs = 120;

// The latest hit per note, so an older timer does not switch off a newer light.
const lightTokens = new Map<number, number>();

export const noKit: KitState = {
  status: 'idle',
  kitName: '',
  progress: 0,
  availableNotes: [],
  warnings: [],
  error: '',
  padSamples: [],
};

export const createKitSlice: StateCreator<AppState, [], [], KitSlice> = (set, get) => ({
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
  padLights: {},
  padsHit: (hits) => {
    if (hits.length === 0) return;
    const lights = { ...get().padLights };
    for (const hit of hits) {
      lights[hit.note] = hit.velocity;
      const token = (lightTokens.get(hit.note) ?? 0) + 1;
      lightTokens.set(hit.note, token);
      setTimeout(() => {
        if (lightTokens.get(hit.note) !== token) return;
        const next = Object.fromEntries(
          Object.entries(get().padLights).filter(([note]) => Number(note) !== hit.note),
        );
        set({ padLights: next });
      }, padLightMs);
    }
    set({ padLights: lights });
  },
});
