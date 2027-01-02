import { useAppStore } from '../store/appStore';
import type { Bridge } from './bridge';
import { newPattern } from '../features/editor/gridModel';
import {
  clipAt,
  newClip,
  placeClip,
  renameClip as renameSongClip,
  setClipFill,
  setTempo,
  songLengthBars,
  timeSignatureAt,
  toEngineSong,
  updateClipGroove,
  type ClipOrigin,
  type Song,
} from '../features/arranger/songModel';
import type { WorkTab } from '../store/songSlice';
import type { ProjectSnapshot } from '../store/projectSlice';
import { projectUiToJson, readProjectUi } from '../features/project/projectModel';
import { defaultMixer } from '../features/mixer/mixerModel';
import {
  exportLimits,
  libraryLimits,
  songLimits,
  type EngineMixer,
  type ProjectCommand,
  type ProjectLoaded,
  type ExportBitDepth,
  type ExportSampleRate,
  type ImportRequest,
  type Pattern,
  type TransportUpdate,
} from './messages';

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
  const stopKitState = bridge.onKitState((state) => {
    store.kitStateReceived(state);
    // A kit that starts loading (after "Find kit…" or any other way) ends the missing-kit notice.
    if (state.status === 'loading') store.missingKitChanged(null);
  });
  const stopGrooveState = bridge.onGrooveState((state) => {
    projectGrooveStateReceived(() => {
      store.grooveStateReceived(state);
    });
  });
  const stopTransportState = bridge.onTransportState(store.transportStateReceived);
  const stopPlayhead = bridge.onPlayhead(store.playheadReceived);
  const stopGrooveLibrary = bridge.onGrooveLibrary(store.grooveLibraryReceived);
  const stopLibraryPreview = bridge.onLibraryPreview(store.libraryPreviewReceived);
  const stopMeters = bridge.onMeters(store.metersReceived);
  const stopExportProgress = bridge.onExportProgress((progress) => {
    useAppStore.getState().exportProgressed(progress.fraction);
  });
  const stopExportDone = bridge.onExportDone(store.exportFinished);
  const stopProject = connectProject(bridge);

  bridge
    .notifyUiReady()
    .then(() => Promise.all([sendSongState(bridge), sendMixer()]))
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
    stopMeters();
    stopExportProgress();
    stopExportDone();
    stopProject();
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

/** Runs an action of the top bar, which shows its error in the LED display. */
function runTopBarAction(action: (bridge: Bridge) => Promise<string | null>): Promise<void> {
  const store = useAppStore.getState();
  return runAction(
    { succeeded: store.transportActionSucceeded, failed: store.transportActionFailed },
    action,
  );
}

/** Changes the given transport settings; the engine answers with a transport state event. */
export function updateTransport(update: TransportUpdate): Promise<void> {
  return runTopBarAction(async (bridge) => {
    const result = await bridge.updateTransport(update);
    return result.ok ? null : result.error;
  });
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

/** Opens the native file dialog for a sample on the pad of this note; the engine reports it
    through kit state events (docs/PLAN_M7.md). */
export function choosePadSample(note: number): Promise<void> {
  return runKitAction(async (bridge) => {
    const result = await bridge.choosePadSample(note);
    return result.ok ? null : result.error;
  });
}

/** Takes the sample off the pad, so it plays the kit's sound again. */
export function clearPadSample(note: number): Promise<void> {
  return runKitAction(async (bridge) => {
    const result = await bridge.clearPadSample(note);
    return result.ok ? null : result.error;
  });
}

export function triggerPad(note: number, velocity: number): Promise<void> {
  useAppStore.getState().padsHit([{ note, velocity }]);
  return runKitAction(async (bridge) => {
    const result = await bridge.triggerPad(note, velocity);
    return result.ok ? null : result.error;
  });
}

/** Opens the native audio settings dialog. */
export function openAudioSettings(): Promise<void> {
  return runTopBarAction(async (bridge) => {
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
  syncOpenClip();
}

export function undoPattern(): void {
  useAppStore.getState().undo();
  schedulePatternSync();
  syncOpenClip();
}

export function redoPattern(): void {
  useAppStore.getState().redo();
  schedulePatternSync();
  syncOpenClip();
}

/** Starts an empty pattern of whole bars in the current time signature. It counts as unsaved. */
export function createPattern(bars: number): void {
  closeOpenClip(false);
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

/** After the handshake the engine gets the UI's song, its start bar and the source to play. */
async function sendSongState(bridge: Bridge): Promise<void> {
  const store = useAppStore.getState();
  const results = await Promise.all([
    bridge.setSong(toEngineSong(store.song)),
    bridge.setSongPosition(Math.min(store.songStartBar, songLimits.maxBars - 1)),
    bridge.setPlaySource(store.playSource),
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
  const sourceBefore = store.playSource;
  store.workTabChanged(tab);
  if (tab === 'editor') startEditorVisit();
  // The Mixer tab keeps the play source and playback (docs/PLAN_M6.md).
  const source = useAppStore.getState().playSource;
  if (source === sourceBefore) return;
  if (source === 'song') await flushPatternSync();
  else await flushSongSync();
  return runSongAction(async (bridge) => {
    const result = await bridge.setPlaySource(source);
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

// Clips in the editor (docs/PLAN_M5.md) ------------------------------------------------------

// Edits of an open clip count as one song step per editor visit.
let editorVisit = 0;

function startEditorVisit(): void {
  editorVisit += 1;
  const store = useAppStore.getState();
  // An undo in the arranger may have taken the open clip away: show the loose pattern again.
  if (store.openClipId !== null && !store.song.clips.some((clip) => clip.id === store.openClipId))
    closeOpenClip(true);
}

/** Copies the editor's pattern into the open clip, if there is one. */
function syncOpenClip(): void {
  const { openClipId, pattern } = useAppStore.getState();
  if (openClipId === null || pattern === null) return;
  editSong((song) => updateClipGroove(song, openClipId, pattern), {
    group: `clip-edit-${String(editorVisit)}`,
  });
}

/** Ends editing the open clip; with restore, the editor gets its loose pattern back. */
function closeOpenClip(restore: boolean): void {
  const store = useAppStore.getState();
  if (store.openClipId === null) return;
  const stash = store.looseEditor;
  store.clipOpened(null);
  store.looseEditorStashed(null);
  if (restore && stash !== null) {
    store.patternRestored(stash);
    schedulePatternSync();
  }
}

/** Shows the clip's groove in the Editor tab; edits change only this clip. */
export async function openClipInEditor(id: string): Promise<void> {
  const store = useAppStore.getState();
  const clip = store.song.clips.find((candidate) => candidate.id === id);
  if (clip === undefined) return;
  await flushPatternSync();
  if (store.openClipId === null)
    store.looseEditorStashed({
      pattern: store.pattern,
      edited: store.patternEdited,
      undoStack: store.undoStack,
      redoStack: store.redoStack,
    });
  store.clipOpened(id);
  store.patternLoaded(clip.groove, false);
  store.songSelectionChanged({ kind: 'clips', ids: [id] });
  schedulePatternSync();
  if (useAppStore.getState().workTab === 'editor') startEditorVisit();
  else await selectWorkTab('editor');
}

/** Renames a clip. The clip open in the editor is renamed through its pattern, so the editor and
    the song keep the same name. */
export function renameClip(id: string, name: string): void {
  const { openClipId } = useAppStore.getState();
  if (openClipId === id) {
    const trimmed = name.trim().slice(0, libraryLimits.maxNameLength);
    if (trimmed !== '')
      editPattern((pattern) =>
        pattern.name === trimmed ? pattern : { ...pattern, name: trimmed },
      );
    return;
  }
  editSong((song) => renameSongClip(song, id, name));
}

/** Closes the open clip and goes back to the song. */
export async function backToArranger(): Promise<void> {
  await flushPatternSync();
  closeOpenClip(true);
  await selectWorkTab('arranger');
}

// Clips from the library ----------------------------------------------------------------------

/** Places a clip; the song's tempo starts at the transport tempo when its first clip is placed. */
function placeNewClip(song: Song, clip: ReturnType<typeof newClip>): Song {
  const { transport } = useAppStore.getState();
  const fresh = song.clips.length === 0 && song.tempoChanges.length === 1;
  const placed = placeClip(song, clip);
  if (placed === song) return song; // it does not fit: the tempo stays too
  return fresh ? setTempo(placed, 0, transport.bpm) : placed;
}

/** Where "Add to song" and "+ New groove" put a clip: at the playhead, or at the song's end if
    a clip is there. */
function placeForNewClip(song: Song): number {
  const start = useAppStore.getState().songStartBar;
  return clipAt(song, start) === undefined ? start : songLengthBars(song);
}

async function readLibraryPattern(bridge: Bridge, id: string) {
  const result = await bridge.readLibraryGroove(id);
  return result.ok
    ? { pattern: result.pattern, error: null }
    : { pattern: null, error: result.error };
}

/** Copies a library groove into a new clip at the bar (by default the playhead) and selects it. */
export function addLibraryGrooveToSong(id: string, bar?: number): Promise<void> {
  return runSongAction(async (bridge) => {
    const { pattern, error } = await readLibraryPattern(bridge, id);
    if (pattern === null) return error;
    const store = useAppStore.getState();
    const entry = store.libraryGrooves.find((groove) => groove.id === id);
    const origin: ClipOrigin | undefined =
      entry === undefined ? undefined : { style: entry.style, part: entry.part };
    const clip = newClip(pattern, bar ?? placeForNewClip(store.song), origin);
    const before = store.song;
    editSong((song) => placeNewClip(song, clip));
    if (useAppStore.getState().song === before) return 'The groove does not fit into the song.';
    useAppStore.getState().songSelectionChanged({ kind: 'clips', ids: [clip.id] });
    return null;
  });
}

/** "Add to song" in the editor: copies the loose pattern into a new clip at the playhead (or the
    song's end) and shows it in the arranger. The editor keeps its pattern. */
export async function addPatternToSong(): Promise<void> {
  const store = useAppStore.getState();
  if (store.pattern === null || store.openClipId !== null) return;
  const clip = newClip(store.pattern, placeForNewClip(store.song));
  editSong((song) => placeNewClip(song, clip));
  if (useAppStore.getState().song === store.song) {
    store.grooveActionFailed('The pattern does not fit into the song.');
    return;
  }
  store.grooveActionSucceeded();
  store.songSelectionChanged({ kind: 'clips', ids: [clip.id] });
  await selectWorkTab('arranger');
}

/** Creates an empty clip and opens it in the editor. */
export async function createClip(bar: number, bars: number): Promise<void> {
  const { song } = useAppStore.getState();
  const pattern = { ...newPattern(bars, timeSignatureAt(song, bar)), name: 'New groove' };
  const clip = newClip(pattern, bar);
  editSong((current) => placeNewClip(current, clip));
  if (!useAppStore.getState().song.clips.some((candidate) => candidate.id === clip.id)) return;
  await openClipInEditor(clip.id);
}

/** "+ New groove": an empty clip of the given bars at the playhead (or the song's end). */
export function createClipAtPlayhead(bars: number): Promise<void> {
  return createClip(placeForNewClip(useAppStore.getState().song), bars);
}

/** Sets the clip's fill to a copy of a library groove, or removes it with null. */
export function setClipFillFromLibrary(clipId: string, id: string | null): Promise<void> {
  if (id === null) {
    editSong((song) => setClipFill(song, clipId, null));
    return Promise.resolve();
  }
  return runSongAction(async (bridge) => {
    const { pattern, error } = await readLibraryPattern(bridge, id);
    if (pattern === null) return error;
    const before = useAppStore.getState().song;
    editSong((song) => setClipFill(song, clipId, pattern));
    return useAppStore.getState().song === before
      ? 'A fill must be shorter than its clip and in the same time signature.'
      : null;
  });
}

// The mixer (docs/PLAN_M6.md) ----------------------------------------------------------------

// Like the pattern and the song, the mixer goes to the engine at most once per animation frame.
let mixerSyncScheduled = false;
let mixerSyncInFlight: Promise<void> = Promise.resolve();

async function sendMixer(): Promise<void> {
  const store = useAppStore.getState();
  if (activeBridge === null) return;

  try {
    const result = await activeBridge.setMixer(store.mixer);
    if (result.ok) store.mixerSyncSucceeded();
    else store.mixerSyncFailed(result.error);
  } catch (error) {
    store.mixerSyncFailed(errorMessage(error));
  }
}

function scheduleMixerSync(): void {
  if (mixerSyncScheduled) return;
  mixerSyncScheduled = true;
  nextFrame(() => {
    if (!mixerSyncScheduled) return;
    mixerSyncScheduled = false;
    mixerSyncInFlight = sendMixer();
  });
}

/** Sends a scheduled mixer update now and waits until the engine has answered. */
export async function flushMixerSync(): Promise<void> {
  if (mixerSyncScheduled) {
    mixerSyncScheduled = false;
    mixerSyncInFlight = sendMixer();
  }
  await mixerSyncInFlight;
}

/** Applies a change to the mixer; the engine gets the result on the next frame. */
export function editMixer(edit: (mixer: EngineMixer) => EngineMixer): void {
  const store = useAppStore.getState();
  const next = edit(store.mixer);
  if (next === store.mixer) return;
  store.mixerChanged(next);
  scheduleMixerSync();
}

/** "Reset mixer": every fader to 0 dB, centred, no mute or solo; the limiter stays as it is. */
export function resetMixer(): void {
  editMixer((mixer) => ({ ...defaultMixer(), limiter: mixer.limiter }));
}

// Export (docs/PLAN_M6.md) -------------------------------------------------------------------

export interface ExportOptions {
  /** The song's loop range instead of the whole song. */
  loopRangeOnly: boolean;
  /** How often the pattern plays. */
  repeats: number;
}

export interface AudioExportOptions extends ExportOptions {
  sampleRate: ExportSampleRate;
  bitDepth: ExportBitDepth;
}

export interface MidiExportOptions extends ExportOptions {
  humanize: boolean;
}

/** The request's source part, for the open dialog's subject. */
function exportSource(options: ExportOptions) {
  const store = useAppStore.getState();
  const song = store.exportDialog !== 'pattern';
  const range = song && options.loopRangeOnly ? store.song.loopRange : null;
  return {
    source: song ? ('song' as const) : ('pattern' as const),
    range,
    repeats: Math.min(exportLimits.maxRepeats, Math.max(1, Math.round(options.repeats))),
  };
}

/** The engine exports what it plays: pending edits and mixer moves go out first. */
async function flushAll(): Promise<void> {
  await Promise.all([flushPatternSync(), flushSongSync(), flushMixerSync()]);
}

/** Asks for the WAV file; the export then runs in the background and reports its progress. */
export async function startAudioExport(options: AudioExportOptions): Promise<void> {
  const store = useAppStore.getState();
  if (activeBridge === null) {
    store.exportFinished({ ok: false, error: 'Engine not connected' });
    return;
  }
  store.exportStarting();
  try {
    await flushAll();
    const result = await activeBridge.exportAudio({
      ...exportSource(options),
      sampleRate: options.sampleRate,
      bitDepth: options.bitDepth,
    });
    if (!result.ok) store.exportFinished(result);
    else if (result.cancelled) store.exportFinished({ ok: true, cancelled: true });
    else store.exportRunning();
  } catch (error) {
    store.exportFinished({ ok: false, error: errorMessage(error) });
  }
}

/** Stops a running WAV export; the engine answers with exportDone (cancelled). */
export async function cancelExport(): Promise<void> {
  if (activeBridge === null) return;
  try {
    await activeBridge.cancelExport();
  } catch (error) {
    useAppStore.getState().exportFinished({ ok: false, error: errorMessage(error) });
  }
}

/** Asks for the MIDI file and writes it. */
export async function startMidiExport(options: MidiExportOptions): Promise<void> {
  const store = useAppStore.getState();
  if (activeBridge === null) {
    store.exportFinished({ ok: false, error: 'Engine not connected' });
    return;
  }
  store.exportStarting();
  try {
    await flushAll();
    store.exportFinished(
      await activeBridge.exportMidi({ ...exportSource(options), humanize: options.humanize }),
    );
  } catch (error) {
    store.exportFinished({ ok: false, error: errorMessage(error) });
  }
}

// Projects (docs/PLAN_M6.md) -----------------------------------------------------------------

let savedProject: ProjectSnapshot | null = null;
const snapshotsBeingSaved = new Map<number, ProjectSnapshot>();
let dirtySent: boolean | null = null;
/** Until the first groove state arrives, the groove the app loaded on start is not a change. */
let awaitingFirstGroove = true;
/** While the app's state goes into the store, the store's changes are not the user's. */
let applyingAppState = false;

function applyAppState(apply: () => void): void {
  applyingAppState = true;
  try {
    apply();
  } finally {
    applyingAppState = false;
  }
}

/** The editor's loose pattern: the one shown, or the one put aside while a clip is open. */
function loosePattern(): Pattern | null {
  const store = useAppStore.getState();
  return store.openClipId === null ? store.pattern : (store.looseEditor?.pattern ?? null);
}

function currentSnapshot(): ProjectSnapshot {
  const store = useAppStore.getState();
  return {
    song: store.song,
    pattern: loosePattern(),
    mixer: store.mixer,
    padNames: store.padNames,
  };
}

function sameMixer(a: EngineMixer, b: EngineMixer): boolean {
  return a === b || JSON.stringify(a) === JSON.stringify(b);
}

/** Unsaved changes of the UI's part. Undoing back to the saved state counts as saved. */
function uiDirty(): boolean {
  if (savedProject === null) return false;
  const now = currentSnapshot();
  return (
    now.song !== savedProject.song ||
    now.pattern !== savedProject.pattern ||
    !sameMixer(now.mixer, savedProject.mixer) ||
    JSON.stringify(now.padNames) !== JSON.stringify(savedProject.padNames)
  );
}

function reportDirty(): void {
  if (applyingAppState) return;
  const dirty = uiDirty();
  if (dirty === dirtySent || activeBridge === null) return;
  dirtySent = dirty;
  activeBridge.setProjectDirty(dirty).catch(() => undefined);
}

function markSaved(snapshot: ProjectSnapshot): void {
  savedProject = snapshot;
  reportDirty();
}

function projectGrooveStateReceived(receive: () => void): void {
  if (!awaitingFirstGroove) {
    receive();
    return;
  }
  awaitingFirstGroove = false;
  applyAppState(receive);
  markSaved(currentSnapshot());
}

/** Puts an opened (or new) project into the store and sends it to the engine. */
function applyProject(project: ProjectLoaded): void {
  const store = useAppStore.getState();
  const { ui, error } = readProjectUi(project.ui, store.transport.bpm);
  awaitingFirstGroove = false;
  applyAppState(() => {
    store.songReplaced(ui.song);
    store.patternLoaded(ui.pattern, false);
    store.mixerChanged(project.mixer);
    store.padNamesReplaced(ui.padNames);
    store.missingKitChanged(project.missingKit);
    store.projectErrorChanged(error);
  });
  markSaved(currentSnapshot());
  schedulePatternSync();
  if (activeBridge !== null) void sendSongState(activeBridge);
}

function connectProject(bridge: Bridge): () => void {
  savedProject = currentSnapshot();
  snapshotsBeingSaved.clear();
  dirtySent = null;
  awaitingFirstGroove = true;

  const stopRequests = bridge.onProjectStateRequest(({ requestId }) => {
    const snapshot = currentSnapshot();
    snapshotsBeingSaved.set(requestId, snapshot);
    bridge
      .provideProjectState(
        requestId,
        projectUiToJson(snapshot.song, snapshot.pattern, snapshot.padNames),
      )
      .catch(() => undefined);
  });
  const stopSaved = bridge.onProjectSaved(({ requestId }) => {
    const snapshot = snapshotsBeingSaved.get(requestId);
    for (const id of snapshotsBeingSaved.keys())
      if (id <= requestId) snapshotsBeingSaved.delete(id);
    if (snapshot !== undefined) markSaved(snapshot);
  });
  const stopLoaded = bridge.onProjectLoaded(applyProject);
  const stopInfo = bridge.onProjectInfo(useAppStore.getState().projectInfoReceived);
  const stopWatching = useAppStore.subscribe(reportDirty);

  return () => {
    stopRequests();
    stopSaved();
    stopLoaded();
    stopInfo();
    stopWatching();
  };
}

/** A File menu command, for the shortcuts the WebView takes before the menu sees them. */
export function runProjectCommand(command: ProjectCommand): Promise<void> {
  if (activeBridge === null) return Promise.resolve();
  return activeBridge.projectCommand(command).catch(() => undefined);
}

/** "Find kit…": the kit dialog; a loaded kit replaces the missing one in the project. */
export function findMissingKit(): Promise<void> {
  return chooseKit();
}
