import { useAppStore } from '../store/appStore';
import type { Bridge } from './bridge';
import { newPattern } from '../features/editor/gridModel';
import { toEngineSong, type Song } from '../features/arranger/songModel';
import type { WorkTab } from '../store/songSlice';
import { songLimits, type ImportRequest, type Pattern, type TransportUpdate } from './messages';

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
  const stopGrooveLibrary = bridge.onGrooveLibrary(store.grooveLibraryReceived);
  const stopLibraryPreview = bridge.onLibraryPreview(store.libraryPreviewReceived);

  bridge
    .notifyUiReady()
    .then(() => sendSongState(bridge))
    .catch(() => {
      store.engineUnavailable();
    });

  return () => {
    stopEngineInfo();
    stopKitState();
    stopGrooveState();
    stopTransportState();
    stopPlayhead();
    stopGrooveLibrary();
    stopLibraryPreview();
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

// The editor sends the whole pattern after edits, at most once per animation frame.
let syncScheduled = false;
let syncInFlight: Promise<void> = Promise.resolve();

function nextFrame(callback: () => void): void {
  if (typeof requestAnimationFrame === 'function') requestAnimationFrame(callback);
  else setTimeout(callback, 16);
}

async function sendPattern(): Promise<void> {
  const store = useAppStore.getState();
  const { pattern } = store;
  if (activeBridge === null || pattern === null) return;

  try {
    const result = await activeBridge.setPattern(pattern);
    if (result.ok) store.patternSyncSucceeded();
    else store.patternSyncFailed(result.error);
  } catch (error) {
    store.patternSyncFailed(errorMessage(error));
  }
}

function schedulePatternSync(): void {
  if (syncScheduled) return;
  syncScheduled = true;
  nextFrame(() => {
    if (!syncScheduled) return; // already flushed
    syncScheduled = false;
    syncInFlight = sendPattern();
  });
}

/** Sends a scheduled pattern update now and waits until the engine has answered. */
export async function flushPatternSync(): Promise<void> {
  if (syncScheduled) {
    syncScheduled = false;
    syncInFlight = sendPattern();
  }
  await syncInFlight;
}

/** Applies an edit to the editor pattern; the engine gets the result on the next frame.
    Edits with the same group (one drag) undo in one step. */
export function editPattern(
  edit: (pattern: Pattern) => Pattern,
  options?: { group?: string },
): void {
  const store = useAppStore.getState();
  if (store.pattern === null) return;
  const next = edit(store.pattern);
  if (next === store.pattern) return;
  store.patternChanged(next, options);
  schedulePatternSync();
}

export function undoPattern(): void {
  useAppStore.getState().undo();
  schedulePatternSync();
}

export function redoPattern(): void {
  useAppStore.getState().redo();
  schedulePatternSync();
}

/** Starts an empty pattern of whole bars in the current time signature. It counts as unsaved. */
export function createPattern(bars: number): void {
  const store = useAppStore.getState();
  store.patternLoaded(newPattern(bars, store.transport.timeSignature), true);
  schedulePatternSync();
}

/** Opens the save dialog for the current pattern, after sending any pending edits. */
export async function saveGroove(): Promise<void> {
  await flushPatternSync();
  const store = useAppStore.getState();
  return runAction(
    { succeeded: store.grooveActionSucceeded, failed: store.grooveActionFailed },
    async (bridge) => {
      const result = await bridge.saveGroove();
      return result.ok ? null : result.error;
    },
  );
}

/** Runs a library action and records its outcome in the store. */
function runLibraryAction(action: (bridge: Bridge) => Promise<string | null>): Promise<void> {
  const store = useAppStore.getState();
  return runAction(
    { succeeded: store.libraryActionSucceeded, failed: store.libraryActionFailed },
    action,
  );
}

/** Plays a library groove in place of the pattern, or ends the preview if it is already playing.
    Pending edits go out first: an edit that arrives during a preview ends it. */
export async function togglePreview(id: string): Promise<void> {
  if (useAppStore.getState().previewId === id) return stopPreview();
  await flushPatternSync();
  return runLibraryAction(async (bridge) => {
    const result = await bridge.previewGroove(id);
    return result.ok ? null : result.error;
  });
}

/** Ends the preview; the editor's pattern plays again. */
export function stopPreview(): Promise<void> {
  return runLibraryAction(async (bridge) => {
    const result = await bridge.stopPreview();
    return result.ok ? null : result.error;
  });
}

/** Loads a library groove into the editor; the engine answers with a groove state event. */
export async function loadLibraryGroove(id: string): Promise<void> {
  await flushPatternSync();
  return runLibraryAction(async (bridge) => {
    const result = await bridge.useGroove(id);
    return result.ok ? null : result.error;
  });
}

/** Opens the file dialog and files the chosen MIDI files under the style and part. */
export function importGrooves(request: ImportRequest): Promise<void> {
  const store = useAppStore.getState();
  return runLibraryAction(async (bridge) => {
    const result = await bridge.importGrooves(request);
    if (!result.ok) return result.error;
    if (!result.cancelled) store.importFinished(result.imported, result.errors);
    return null;
  });
}

export function renameGroove(id: string, name: string): Promise<void> {
  return runLibraryAction(async (bridge) => {
    const result = await bridge.renameGroove(id, name);
    return result.ok ? null : result.error;
  });
}

export function removeGroove(id: string): Promise<void> {
  return runLibraryAction(async (bridge) => {
    const result = await bridge.removeGroove(id);
    return result.ok ? null : result.error;
  });
}

// The song ------------------------------------------------------------------------------------

function playSourceFor(tab: WorkTab) {
  return tab === 'arranger' ? 'song' : 'pattern';
}

/** After the handshake the engine gets the UI's song, its start bar and the source to play. */
async function sendSongState(bridge: Bridge): Promise<void> {
  const store = useAppStore.getState();
  const results = await Promise.all([
    bridge.setSong(toEngineSong(store.song)),
    bridge.setSongPosition(Math.min(store.songStartBar, songLimits.maxBars - 1)),
    bridge.setPlaySource(playSourceFor(store.workTab)),
  ]);
  for (const result of results) {
    if (!result.ok) {
      store.songSyncFailed(result.error);
      return;
    }
  }
}

// Like the pattern, the whole song goes to the engine at most once per animation frame.
let songSyncScheduled = false;
let songSyncInFlight: Promise<void> = Promise.resolve();

async function sendSong(): Promise<void> {
  const store = useAppStore.getState();
  if (activeBridge === null) return;

  try {
    const result = await activeBridge.setSong(toEngineSong(store.song));
    if (result.ok) store.songSyncSucceeded();
    else store.songSyncFailed(result.error);
  } catch (error) {
    store.songSyncFailed(errorMessage(error));
  }
}

function scheduleSongSync(): void {
  if (songSyncScheduled) return;
  songSyncScheduled = true;
  nextFrame(() => {
    if (!songSyncScheduled) return;
    songSyncScheduled = false;
    songSyncInFlight = sendSong();
  });
}

/** Sends a scheduled song update now and waits until the engine has answered. */
export async function flushSongSync(): Promise<void> {
  if (songSyncScheduled) {
    songSyncScheduled = false;
    songSyncInFlight = sendSong();
  }
  await songSyncInFlight;
}

/** Applies an edit to the song; the engine gets the result on the next frame. Edits with the
    same group (one drag) undo in one step. */
export function editSong(edit: (song: Song) => Song, options?: { group?: string }): void {
  const store = useAppStore.getState();
  const next = edit(store.song);
  if (next === store.song) return;
  store.songChanged(next, options);
  scheduleSongSync();
}

export function undoSong(): void {
  useAppStore.getState().songUndo();
  scheduleSongSync();
}

export function redoSong(): void {
  useAppStore.getState().songRedo();
  scheduleSongSync();
}

function runSongAction(action: (bridge: Bridge) => Promise<string | null>): Promise<void> {
  const store = useAppStore.getState();
  return runAction({ succeeded: store.songSyncSucceeded, failed: store.songSyncFailed }, action);
}

/** Switches the work area; Play then plays the song (Arranger) or the pattern (Editor). The
    engine stops the transport when the source changes. */
export async function selectWorkTab(tab: WorkTab): Promise<void> {
  const store = useAppStore.getState();
  if (store.workTab === tab) return;
  store.workTabChanged(tab);
  if (tab === 'arranger') await flushPatternSync();
  else await flushSongSync();
  return runSongAction(async (bridge) => {
    const result = await bridge.setPlaySource(playSourceFor(tab));
    return result.ok ? null : result.error;
  });
}

/** Moves the bar Play starts the song from. */
export function setSongStart(bar: number): Promise<void> {
  const store = useAppStore.getState();
  const start = Math.min(Math.max(0, Math.round(bar)), songLimits.maxBars - 1);
  store.songStartBarChanged(start);
  return runSongAction(async (bridge) => {
    const result = await bridge.setSongPosition(start);
    return result.ok ? null : result.error;
  });
}
