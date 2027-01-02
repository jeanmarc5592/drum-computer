import type { StateCreator } from 'zustand';
import type { Playhead, TransportState } from '../bridge/messages';
import type { AppState } from './appStore';

export interface TransportSlice {
  /** Mirror of the engine's transport state. */
  transport: TransportState;
  playhead: Playhead;
  /** The last failed action of the top bar (transport, audio settings), if any. */
  transportActionError: string | null;
  transportStateReceived: (state: TransportState) => void;
  playheadReceived: (playhead: Playhead) => void;
  transportActionFailed: (error: string) => void;
  transportActionSucceeded: () => void;
}

/** The engine's defaults, shown until the first transportState event arrives. */
export const defaultTransport: TransportState = {
  playing: false,
  countingIn: false,
  bpm: 120,
  timeSignature: { numerator: 4, denominator: 4 },
  loop: true,
  metronome: true,
  countIn: false,
  grooveVolume: 1,
  metronomeVolume: 1,
  humanizeTiming: 0,
  humanizeVelocity: 0,
};

export const stoppedPlayhead: Playhead = {
  playing: false,
  countingIn: false,
  bar: 0,
  beat: 0,
  tick: 0,
};

export const createTransportSlice: StateCreator<AppState, [], [], TransportSlice> = (set, get) => ({
  transport: defaultTransport,
  playhead: stoppedPlayhead,
  transportActionError: null,
  transportStateReceived: (state) => {
    set({ transport: state });
  },
  playheadReceived: (playhead) => {
    set({ playhead });
    get().padsHit(playhead.hits ?? []);
  },
  transportActionFailed: (error) => {
    set({ transportActionError: error });
  },
  transportActionSucceeded: () => {
    set({ transportActionError: null });
  },
});
