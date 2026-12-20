import { describe, expect, it } from 'vitest';
import { useAppStore } from './appStore';

const info = { appVersion: '0.0.1', juceVersion: 'JUCE v9.0.7' };

describe('connection slice', () => {
  it('starts connecting, without engine info and with an idle ping', () => {
    const state = useAppStore.getState();
    expect(state.engineStatus).toBe('connecting');
    expect(state.engineInfo).toBeNull();
    expect(state.ping).toEqual({ state: 'idle' });
  });

  it('stores the engine info once connected', () => {
    useAppStore.getState().engineConnected(info);
    expect(useAppStore.getState().engineStatus).toBe('connected');
    expect(useAppStore.getState().engineInfo).toEqual(info);
  });

  it('marks the engine unavailable', () => {
    useAppStore.getState().engineUnavailable();
    expect(useAppStore.getState().engineStatus).toBe('unavailable');
  });

  it('tracks a ping from pending to replied', () => {
    useAppStore.getState().pingStarted();
    expect(useAppStore.getState().ping).toEqual({ state: 'pending' });
    useAppStore.getState().pingReplied('pong');
    expect(useAppStore.getState().ping).toEqual({ state: 'replied', reply: 'pong' });
  });

  it('tracks a failed ping', () => {
    useAppStore.getState().pingFailed('engine said no');
    expect(useAppStore.getState().ping).toEqual({ state: 'failed', error: 'engine said no' });
  });

  it('is reset between tests', () => {
    expect(useAppStore.getState().engineStatus).toBe('connecting');
  });
});
