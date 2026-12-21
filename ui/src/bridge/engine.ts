import { useAppStore } from '../store/appStore';
import type { Bridge } from './bridge';

// The bridge lives outside React and writes engine state into the store.
let activeBridge: Bridge | null = null;

function errorMessage(error: unknown): string {
  return error instanceof Error ? error.message : String(error);
}

/** Connects the UI to the engine: listens for engine events, then performs the handshake. */
export function connectEngine(bridge: Bridge): () => void {
  activeBridge = bridge;
  const store = useAppStore.getState();
  const stopEngineInfo = bridge.onEngineInfo(store.engineConnected);
  const stopKitState = bridge.onKitState(store.kitStateReceived);

  bridge.notifyUiReady().catch(() => {
    store.engineUnavailable();
  });

  return () => {
    stopEngineInfo();
    stopKitState();
    if (activeBridge === bridge) activeBridge = null;
  };
}

/** Runs a kit or pad action and records its outcome in the store. */
async function runKitAction(action: (bridge: Bridge) => Promise<string | null>): Promise<void> {
  const store = useAppStore.getState();

  if (activeBridge === null) {
    store.kitActionFailed('Engine not connected');
    return;
  }

  try {
    const error = await action(activeBridge);
    if (error === null) store.kitActionSucceeded();
    else store.kitActionFailed(error);
  } catch (error) {
    store.kitActionFailed(errorMessage(error));
  }
}

/** Opens the native file dialog; the engine reports loading progress through kit state events. */
export function chooseKit(): Promise<void> {
  return runKitAction(async (bridge) => {
    const result = await bridge.chooseKit();
    return result.ok ? null : result.error;
  });
}

export function triggerPad(note: number, velocity: number): Promise<void> {
  return runKitAction(async (bridge) => {
    const result = await bridge.triggerPad(note, velocity);
    return result.ok ? null : result.error;
  });
}

export function openAudioSettings(): Promise<void> {
  return runKitAction(async (bridge) => {
    await bridge.openAudioSettings();
    return null;
  });
}

export async function pingEngine(message: string): Promise<void> {
  const store = useAppStore.getState();

  if (activeBridge === null) {
    store.pingFailed('Engine not connected');
    return;
  }

  store.pingStarted();

  try {
    const result = await activeBridge.ping(message);
    if (result.ok) store.pingReplied(result.reply);
    else store.pingFailed(result.error);
  } catch (error) {
    store.pingFailed(errorMessage(error));
  }
}
