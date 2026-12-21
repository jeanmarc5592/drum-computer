import { useAppStore } from '../store/appStore';
import type { Bridge } from './bridge';
import type { TransportUpdate } from './messages';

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
  const stopGrooveState = bridge.onGrooveState(store.grooveStateReceived);
  const stopTransportState = bridge.onTransportState(store.transportStateReceived);
  const stopPlayhead = bridge.onPlayhead(store.playheadReceived);

  bridge.notifyUiReady().catch(() => {
    store.engineUnavailable();
  });

  return () => {
    stopEngineInfo();
    stopKitState();
    stopGrooveState();
    stopTransportState();
    stopPlayhead();
    if (activeBridge === bridge) activeBridge = null;
  };
}

interface ActionOutcome {
  succeeded: () => void;
  failed: (error: string) => void;
}

/** Runs a bridge action that returns an error message or null, and reports the outcome. */
async function runAction(
  outcome: ActionOutcome,
  action: (bridge: Bridge) => Promise<string | null>,
): Promise<void> {
  if (activeBridge === null) {
    outcome.failed('Engine not connected');
    return;
  }

  try {
    const error = await action(activeBridge);
    if (error === null) outcome.succeeded();
    else outcome.failed(error);
  } catch (error) {
    outcome.failed(errorMessage(error));
  }
}

/** Runs a kit or pad action and records its outcome in the store. */
function runKitAction(action: (bridge: Bridge) => Promise<string | null>): Promise<void> {
  const store = useAppStore.getState();
  return runAction({ succeeded: store.kitActionSucceeded, failed: store.kitActionFailed }, action);
}

/** Opens the native file dialog; the engine reports the result through groove state events. */
export function chooseGroove(): Promise<void> {
  const store = useAppStore.getState();
  return runAction(
    { succeeded: store.grooveActionSucceeded, failed: store.grooveActionFailed },
    async (bridge) => {
      const result = await bridge.chooseGroove();
      return result.ok ? null : result.error;
    },
  );
}

/** Changes the given transport settings; the engine answers with a transport state event. */
export function updateTransport(update: TransportUpdate): Promise<void> {
  const store = useAppStore.getState();
  return runAction(
    { succeeded: store.transportActionSucceeded, failed: store.transportActionFailed },
    async (bridge) => {
      const result = await bridge.updateTransport(update);
      return result.ok ? null : result.error;
    },
  );
}

/** Starts playback from the beginning, or stops it. */
export function togglePlayback(): Promise<void> {
  return updateTransport({ playing: !useAppStore.getState().transport.playing });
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
