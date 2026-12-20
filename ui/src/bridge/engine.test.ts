import { afterEach, describe, expect, it } from 'vitest';
import { useAppStore } from '../store/appStore';
import { FakeBridge } from '../test/fakeBridge';
import { connectEngine, pingEngine } from './engine';

const info = { appVersion: '0.0.1', juceVersion: 'JUCE v9.0.7' };

let disconnect: (() => void) | undefined;

afterEach(() => {
  disconnect?.();
  disconnect = undefined;
});

describe('connectEngine', () => {
  it('tells the engine the UI is ready', () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    expect(bridge.uiReadyCalls).toBe(1);
  });

  it('stores engine info sent by the engine', () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    bridge.emitEngineInfo(info);
    expect(useAppStore.getState().engineStatus).toBe('connected');
    expect(useAppStore.getState().engineInfo).toEqual(info);
  });

  it('marks the engine unavailable when the handshake fails', async () => {
    const bridge = new FakeBridge();
    bridge.uiReadyError = new Error('no backend');
    disconnect = connectEngine(bridge);
    await expect.poll(() => useAppStore.getState().engineStatus).toBe('unavailable');
  });

  it('stops listening after disconnecting', () => {
    const bridge = new FakeBridge();
    connectEngine(bridge)();
    expect(bridge.listenerCount).toBe(0);
  });
});

describe('pingEngine', () => {
  it('stores the reply of the engine', async () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    await pingEngine('hello');
    expect(bridge.pingMessages).toEqual(['hello']);
    expect(useAppStore.getState().ping).toEqual({ state: 'replied', reply: 'pong' });
  });

  it('stores an error reply', async () => {
    const bridge = new FakeBridge();
    bridge.pingResult = { ok: false, error: 'too long' };
    disconnect = connectEngine(bridge);
    await pingEngine('hello');
    expect(useAppStore.getState().ping).toEqual({ state: 'failed', error: 'too long' });
  });

  it('stores a failure when the call is rejected', async () => {
    const bridge = new FakeBridge();
    bridge.pingResult = new Error('connection lost');
    disconnect = connectEngine(bridge);
    await pingEngine('hello');
    expect(useAppStore.getState().ping).toEqual({ state: 'failed', error: 'connection lost' });
  });

  it('fails without a connected engine', async () => {
    await pingEngine('hello');
    expect(useAppStore.getState().ping).toEqual({
      state: 'failed',
      error: 'Engine not connected',
    });
  });
});
