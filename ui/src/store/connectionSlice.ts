import type { StateCreator } from 'zustand';
import type { EngineInfo } from '../bridge/messages';
import type { AppState } from './appStore';

export type EngineStatus = 'connecting' | 'connected' | 'unavailable';

export type PingState =
  | { state: 'idle' }
  | { state: 'pending' }
  | { state: 'replied'; reply: string }
  | { state: 'failed'; error: string };

export interface ConnectionSlice {
  engineStatus: EngineStatus;
  engineInfo: EngineInfo | null;
  ping: PingState;
  engineConnected: (info: EngineInfo) => void;
  engineUnavailable: () => void;
  pingStarted: () => void;
  pingReplied: (reply: string) => void;
  pingFailed: (error: string) => void;
}

export const createConnectionSlice: StateCreator<AppState, [], [], ConnectionSlice> = (set) => ({
  engineStatus: 'connecting',
  engineInfo: null,
  ping: { state: 'idle' },
  engineConnected: (info) => {
    set({ engineStatus: 'connected', engineInfo: info });
  },
  engineUnavailable: () => {
    set({ engineStatus: 'unavailable' });
  },
  pingStarted: () => {
    set({ ping: { state: 'pending' } });
  },
  pingReplied: (reply) => {
    set({ ping: { state: 'replied', reply } });
  },
  pingFailed: (error) => {
    set({ ping: { state: 'failed', error } });
  },
});
