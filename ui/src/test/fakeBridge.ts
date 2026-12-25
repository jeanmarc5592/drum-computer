import type { Bridge } from '../bridge/bridge';
import type {
  ChooseGrooveResult,
  ChooseKitResult,
  EngineInfo,
  GrooveLibrary,
  GrooveState,
  ImportGroovesResult,
  ImportRequest,
  KitState,
  ChoosePadSampleResult,
  ClearPadSampleResult,
  LibraryActionResult,
  LibraryPreview,
  Meters,
  ExportAudioRequest,
  ExportMidiRequest,
  ExportProgress,
  ExportResult,
  ExportStartResult,
  ProjectCommand,
  ProjectInfo,
  ProjectLoaded,
  ProjectSaved,
  ProjectStateRequest,
  EngineMixer,
  MixerActionResult,
  Pattern,
  PingResult,
  Playhead,
  PlaySource,
  EngineSong,
  SongActionResult,
  ReadLibraryGrooveResult,
  SaveGrooveResult,
  SetPatternResult,
  TransportState,
  TransportUpdate,
  TriggerPadResult,
  UpdateTransportResult,
} from '../bridge/messages';

/** In-memory Bridge for tests: records calls and lets tests emit engine events. */
export class FakeBridge implements Bridge {
  pingMessages: string[] = [];
  uiReadyCalls = 0;
  chooseKitCalls = 0;
  /** The notes of choosePadSample and clearPadSample calls, in order. */
  choosePadSampleCalls: number[] = [];
  clearPadSampleCalls: number[] = [];
  openAudioSettingsCalls = 0;
  padHits: { note: number; velocity: number }[] = [];
  chooseGrooveCalls = 0;
  transportUpdates: TransportUpdate[] = [];
  patterns: Pattern[] = [];
  saveGrooveCalls = 0;
  previewedIds: string[] = [];
  stopPreviewCalls = 0;
  usedIds: string[] = [];
  importRequests: ImportRequest[] = [];
  renames: { id: string; name: string }[] = [];
  removedIds: string[] = [];
  songs: EngineSong[] = [];
  playSources: PlaySource[] = [];
  songPositions: number[] = [];
  readIds: string[] = [];
  mixers: EngineMixer[] = [];
  audioExports: ExportAudioRequest[] = [];
  midiExports: ExportMidiRequest[] = [];
  cancelExportCalls = 0;
  providedProjectStates: { requestId: number; ui: Record<string, unknown> }[] = [];
  projectDirtyCalls: boolean[] = [];
  projectCommands: ProjectCommand[] = [];

  pingResult: PingResult | Error = { ok: true, reply: 'pong', echo: '' };
  uiReadyError: Error | null = null;
  chooseKitResult: ChooseKitResult | Error = { ok: true, cancelled: false };
  triggerPadResult: TriggerPadResult | Error = { ok: true };
  choosePadSampleResult: ChoosePadSampleResult | Error = { ok: true, cancelled: false };
  clearPadSampleResult: ClearPadSampleResult | Error = { ok: true };
  openAudioSettingsError: Error | null = null;
  chooseGrooveResult: ChooseGrooveResult | Error = { ok: true, cancelled: false };
  updateTransportResult: UpdateTransportResult | Error = { ok: true };
  setPatternResult: SetPatternResult | Error = { ok: true };
  saveGrooveResult: SaveGrooveResult | Error = { ok: true, cancelled: false };
  libraryActionResult: LibraryActionResult | Error = { ok: true };
  songActionResult: SongActionResult | Error = { ok: true };
  mixerActionResult: MixerActionResult | Error = { ok: true };
  exportStartResult: ExportStartResult | Error = { ok: true, cancelled: false };
  exportMidiResult: ExportResult | Error = { ok: true, cancelled: false, path: '/music/song.mid' };
  /** Replies of readLibraryGroove by id; an unknown id fails. */
  libraryPatterns: Record<string, Pattern> = {};
  importGroovesResult: ImportGroovesResult | Error = {
    ok: true,
    cancelled: false,
    imported: 1,
    errors: [],
  };

  private engineInfoListeners = new Set<(info: EngineInfo) => void>();
  private kitStateListeners = new Set<(state: KitState) => void>();
  private grooveStateListeners = new Set<(state: GrooveState) => void>();
  private transportStateListeners = new Set<(state: TransportState) => void>();
  private playheadListeners = new Set<(playhead: Playhead) => void>();
  private grooveLibraryListeners = new Set<(library: GrooveLibrary) => void>();
  private libraryPreviewListeners = new Set<(preview: LibraryPreview) => void>();
  private metersListeners = new Set<(meters: Meters) => void>();
  private exportProgressListeners = new Set<(progress: ExportProgress) => void>();
  private exportDoneListeners = new Set<(result: ExportResult) => void>();
  private projectStateRequestListeners = new Set<(request: ProjectStateRequest) => void>();
  private projectLoadedListeners = new Set<(project: ProjectLoaded) => void>();
  private projectSavedListeners = new Set<(saved: ProjectSaved) => void>();
  private projectInfoListeners = new Set<(info: ProjectInfo) => void>();

  ping(message: string): Promise<PingResult> {
    this.pingMessages.push(message);
    const result = this.pingResult;
    return result instanceof Error
      ? Promise.reject(result)
      : Promise.resolve(result.ok ? { ...result, echo: message } : result);
  }

  notifyUiReady(): Promise<void> {
    this.uiReadyCalls += 1;
    return this.uiReadyError === null ? Promise.resolve() : Promise.reject(this.uiReadyError);
  }

  chooseKit(): Promise<ChooseKitResult> {
    this.chooseKitCalls += 1;
    return settle(this.chooseKitResult);
  }

  choosePadSample(note: number): Promise<ChoosePadSampleResult> {
    this.choosePadSampleCalls.push(note);
    return settle(this.choosePadSampleResult);
  }

  clearPadSample(note: number): Promise<ClearPadSampleResult> {
    this.clearPadSampleCalls.push(note);
    return settle(this.clearPadSampleResult);
  }

  triggerPad(note: number, velocity: number): Promise<TriggerPadResult> {
    this.padHits.push({ note, velocity });
    return settle(this.triggerPadResult);
  }

  openAudioSettings(): Promise<void> {
    this.openAudioSettingsCalls += 1;
    return this.openAudioSettingsError === null
      ? Promise.resolve()
      : Promise.reject(this.openAudioSettingsError);
  }

  onEngineInfo(listener: (info: EngineInfo) => void): () => void {
    return subscribe(this.engineInfoListeners, listener);
  }

  onKitState(listener: (state: KitState) => void): () => void {
    return subscribe(this.kitStateListeners, listener);
  }

  chooseGroove(): Promise<ChooseGrooveResult> {
    this.chooseGrooveCalls += 1;
    return settle(this.chooseGrooveResult);
  }

  updateTransport(update: TransportUpdate): Promise<UpdateTransportResult> {
    this.transportUpdates.push(update);
    return settle(this.updateTransportResult);
  }

  setPattern(pattern: Pattern): Promise<SetPatternResult> {
    this.patterns.push(pattern);
    return settle(this.setPatternResult);
  }

  saveGroove(): Promise<SaveGrooveResult> {
    this.saveGrooveCalls += 1;
    return settle(this.saveGrooveResult);
  }

  previewGroove(id: string): Promise<LibraryActionResult> {
    this.previewedIds.push(id);
    return settle(this.libraryActionResult);
  }

  stopPreview(): Promise<LibraryActionResult> {
    this.stopPreviewCalls += 1;
    return settle(this.libraryActionResult);
  }

  useGroove(id: string): Promise<LibraryActionResult> {
    this.usedIds.push(id);
    return settle(this.libraryActionResult);
  }

  importGrooves(request: ImportRequest): Promise<ImportGroovesResult> {
    this.importRequests.push(request);
    return settle(this.importGroovesResult);
  }

  renameGroove(id: string, name: string): Promise<LibraryActionResult> {
    this.renames.push({ id, name });
    return settle(this.libraryActionResult);
  }

  removeGroove(id: string): Promise<LibraryActionResult> {
    this.removedIds.push(id);
    return settle(this.libraryActionResult);
  }

  setSong(song: EngineSong): Promise<SongActionResult> {
    this.songs.push(song);
    return settle(this.songActionResult);
  }

  setPlaySource(source: PlaySource): Promise<SongActionResult> {
    this.playSources.push(source);
    return settle(this.songActionResult);
  }

  setSongPosition(bar: number): Promise<SongActionResult> {
    this.songPositions.push(bar);
    return settle(this.songActionResult);
  }

  readLibraryGroove(id: string): Promise<ReadLibraryGrooveResult> {
    this.readIds.push(id);
    const pattern = this.libraryPatterns[id];
    return Promise.resolve(
      pattern === undefined ? { ok: false, error: `unknown groove ${id}` } : { ok: true, pattern },
    );
  }

  setMixer(mixer: EngineMixer): Promise<MixerActionResult> {
    this.mixers.push(mixer);
    return settle(this.mixerActionResult);
  }

  onMeters(listener: (meters: Meters) => void): () => void {
    return subscribe(this.metersListeners, listener);
  }

  exportAudio(request: ExportAudioRequest): Promise<ExportStartResult> {
    this.audioExports.push(request);
    return settle(this.exportStartResult);
  }

  cancelExport(): Promise<void> {
    this.cancelExportCalls += 1;
    return Promise.resolve();
  }

  exportMidi(request: ExportMidiRequest): Promise<ExportResult> {
    this.midiExports.push(request);
    return settle(this.exportMidiResult);
  }

  onExportProgress(listener: (progress: ExportProgress) => void): () => void {
    return subscribe(this.exportProgressListeners, listener);
  }

  onExportDone(listener: (result: ExportResult) => void): () => void {
    return subscribe(this.exportDoneListeners, listener);
  }

  emitExportProgress(progress: ExportProgress): void {
    this.exportProgressListeners.forEach((listener) => {
      listener(progress);
    });
  }

  emitExportDone(result: ExportResult): void {
    this.exportDoneListeners.forEach((listener) => {
      listener(result);
    });
  }

  provideProjectState(requestId: number, ui: Record<string, unknown>): Promise<void> {
    this.providedProjectStates.push({ requestId, ui });
    return Promise.resolve();
  }

  setProjectDirty(dirty: boolean): Promise<void> {
    this.projectDirtyCalls.push(dirty);
    return Promise.resolve();
  }

  projectCommand(command: ProjectCommand): Promise<void> {
    this.projectCommands.push(command);
    return Promise.resolve();
  }

  onProjectStateRequest(listener: (request: ProjectStateRequest) => void): () => void {
    return subscribe(this.projectStateRequestListeners, listener);
  }

  onProjectLoaded(listener: (project: ProjectLoaded) => void): () => void {
    return subscribe(this.projectLoadedListeners, listener);
  }

  onProjectSaved(listener: (saved: ProjectSaved) => void): () => void {
    return subscribe(this.projectSavedListeners, listener);
  }

  onProjectInfo(listener: (info: ProjectInfo) => void): () => void {
    return subscribe(this.projectInfoListeners, listener);
  }

  emitProjectStateRequest(request: ProjectStateRequest): void {
    this.projectStateRequestListeners.forEach((listener) => {
      listener(request);
    });
  }

  emitProjectLoaded(project: ProjectLoaded): void {
    this.projectLoadedListeners.forEach((listener) => {
      listener(project);
    });
  }

  emitProjectSaved(saved: ProjectSaved): void {
    this.projectSavedListeners.forEach((listener) => {
      listener(saved);
    });
  }

  emitProjectInfo(info: ProjectInfo): void {
    this.projectInfoListeners.forEach((listener) => {
      listener(info);
    });
  }

  emitMeters(meters: Meters): void {
    this.metersListeners.forEach((listener) => {
      listener(meters);
    });
  }

  onGrooveLibrary(listener: (library: GrooveLibrary) => void): () => void {
    return subscribe(this.grooveLibraryListeners, listener);
  }

  onLibraryPreview(listener: (preview: LibraryPreview) => void): () => void {
    return subscribe(this.libraryPreviewListeners, listener);
  }

  emitGrooveLibrary(library: GrooveLibrary): void {
    this.grooveLibraryListeners.forEach((listener) => {
      listener(library);
    });
  }

  emitLibraryPreview(preview: LibraryPreview): void {
    this.libraryPreviewListeners.forEach((listener) => {
      listener(preview);
    });
  }

  onGrooveState(listener: (state: GrooveState) => void): () => void {
    return subscribe(this.grooveStateListeners, listener);
  }

  onTransportState(listener: (state: TransportState) => void): () => void {
    return subscribe(this.transportStateListeners, listener);
  }

  onPlayhead(listener: (playhead: Playhead) => void): () => void {
    return subscribe(this.playheadListeners, listener);
  }

  emitGrooveState(state: GrooveState): void {
    this.grooveStateListeners.forEach((listener) => {
      listener(state);
    });
  }

  emitTransportState(state: TransportState): void {
    this.transportStateListeners.forEach((listener) => {
      listener(state);
    });
  }

  emitPlayhead(playhead: Playhead): void {
    this.playheadListeners.forEach((listener) => {
      listener(playhead);
    });
  }

  get eventListenerCount(): number {
    return (
      this.engineInfoListeners.size +
      this.kitStateListeners.size +
      this.grooveStateListeners.size +
      this.transportStateListeners.size +
      this.playheadListeners.size +
      this.grooveLibraryListeners.size +
      this.libraryPreviewListeners.size +
      this.metersListeners.size +
      this.exportProgressListeners.size +
      this.exportDoneListeners.size +
      this.projectStateRequestListeners.size +
      this.projectLoadedListeners.size +
      this.projectSavedListeners.size +
      this.projectInfoListeners.size
    );
  }

  emitEngineInfo(info: EngineInfo): void {
    this.engineInfoListeners.forEach((listener) => {
      listener(info);
    });
  }

  emitKitState(state: KitState): void {
    this.kitStateListeners.forEach((listener) => {
      listener(state);
    });
  }

  get listenerCount(): number {
    return this.engineInfoListeners.size;
  }

  get kitStateListenerCount(): number {
    return this.kitStateListeners.size;
  }
}

function settle<T>(result: T | Error): Promise<T> {
  return result instanceof Error ? Promise.reject(result) : Promise.resolve(result);
}

function subscribe<T>(listeners: Set<(value: T) => void>, listener: (value: T) => void) {
  listeners.add(listener);
  return () => {
    listeners.delete(listener);
  };
}
