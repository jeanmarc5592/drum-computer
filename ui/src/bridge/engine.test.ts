import { afterEach, describe, expect, it } from 'vitest';
import { useAppStore } from '../store/appStore';
import type { KitState } from './messages';
import { FakeBridge } from '../test/fakeBridge';
import { chooseKit, connectEngine, openAudioSettings, pingEngine, triggerPad } from './engine';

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

const kitReady: KitState = {
  status: 'ready',
  kitName: 'Rock Kit',
  progress: 1,
  availableNotes: [36],
  warnings: [],
  error: '',
};

describe('kit state', () => {
  it('stores kit states sent by the engine', () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    bridge.emitKitState(kitReady);
    expect(useAppStore.getState().kit.kitName).toBe('Rock Kit');
  });

  it('stops listening for kit states after disconnecting', () => {
    const bridge = new FakeBridge();
    connectEngine(bridge)();
    expect(bridge.kitStateListenerCount).toBe(0);
  });
});

describe('chooseKit', () => {
  it('asks the engine to open the kit dialog', async () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    await chooseKit();
    expect(bridge.chooseKitCalls).toBe(1);
    expect(useAppStore.getState().kitActionError).toBeNull();
  });

  it('stores an error reply', async () => {
    const bridge = new FakeBridge();
    bridge.chooseKitResult = { ok: false, error: 'a file dialog is already open' };
    disconnect = connectEngine(bridge);
    await chooseKit();
    expect(useAppStore.getState().kitActionError).toBe('a file dialog is already open');
  });

  it('stores a rejected call', async () => {
    const bridge = new FakeBridge();
    bridge.chooseKitResult = new Error('connection lost');
    disconnect = connectEngine(bridge);
    await chooseKit();
    expect(useAppStore.getState().kitActionError).toBe('connection lost');
  });

  it('fails without a connected engine', async () => {
    await chooseKit();
    expect(useAppStore.getState().kitActionError).toBe('Engine not connected');
  });
});

describe('triggerPad', () => {
  it('sends the note and velocity to the engine', async () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    await triggerPad(38, 90);
    expect(bridge.padHits).toEqual([{ note: 38, velocity: 90 }]);
  });

  it('stores an error reply', async () => {
    const bridge = new FakeBridge();
    bridge.triggerPadResult = { ok: false, error: 'too many pad hits at once' };
    disconnect = connectEngine(bridge);
    await triggerPad(38, 90);
    expect(useAppStore.getState().kitActionError).toBe('too many pad hits at once');
  });

  it('clears an earlier error after a successful hit', async () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    useAppStore.getState().kitActionFailed('old error');
    await triggerPad(38, 90);
    expect(useAppStore.getState().kitActionError).toBeNull();
  });
});

describe('openAudioSettings', () => {
  it('asks the engine to open the audio settings', async () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    await openAudioSettings();
    expect(bridge.openAudioSettingsCalls).toBe(1);
  });

  it('stores a rejected call', async () => {
    const bridge = new FakeBridge();
    bridge.openAudioSettingsError = new Error('connection lost');
    disconnect = connectEngine(bridge);
    await openAudioSettings();
    expect(useAppStore.getState().kitActionError).toBe('connection lost');
  });
});
