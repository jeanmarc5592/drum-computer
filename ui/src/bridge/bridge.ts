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
} from './messages';

/** Everything the UI may ask of the C++ engine. Tests use a fake implementation. */
export interface Bridge {
  ping(message: string): Promise<PingResult>;
  notifyUiReady(): Promise<void>;
  chooseKit(): Promise<ChooseKitResult>;
  /** Opens a file dialog for a sample to put on the pad of this note (docs/PLAN_M7.md). */
  choosePadSample(note: number): Promise<ChoosePadSampleResult>;
  /** Takes the sample off the pad, so it plays the kit's sound again. */
  clearPadSample(note: number): Promise<ClearPadSampleResult>;
  triggerPad(note: number, velocity: number): Promise<TriggerPadResult>;
  openAudioSettings(): Promise<void>;
  onEngineInfo(listener: (info: EngineInfo) => void): () => void;
  onKitState(listener: (state: KitState) => void): () => void;
  chooseGroove(): Promise<ChooseGrooveResult>;
  updateTransport(update: TransportUpdate): Promise<UpdateTransportResult>;
  onGrooveState(listener: (state: GrooveState) => void): () => void;
  onTransportState(listener: (state: TransportState) => void): () => void;
  onPlayhead(listener: (playhead: Playhead) => void): () => void;
  setPattern(pattern: Pattern): Promise<SetPatternResult>;
  saveGroove(): Promise<SaveGrooveResult>;
  previewGroove(id: string): Promise<LibraryActionResult>;
  stopPreview(): Promise<LibraryActionResult>;
  useGroove(id: string): Promise<LibraryActionResult>;
  importGrooves(request: ImportRequest): Promise<ImportGroovesResult>;
  renameGroove(id: string, name: string): Promise<LibraryActionResult>;
  removeGroove(id: string): Promise<LibraryActionResult>;
  onGrooveLibrary(listener: (library: GrooveLibrary) => void): () => void;
  onLibraryPreview(listener: (preview: LibraryPreview) => void): () => void;
  setSong(song: EngineSong): Promise<SongActionResult>;
  setPlaySource(source: PlaySource): Promise<SongActionResult>;
  setSongPosition(bar: number): Promise<SongActionResult>;
  readLibraryGroove(id: string): Promise<ReadLibraryGrooveResult>;
  setMixer(mixer: EngineMixer): Promise<MixerActionResult>;
  onMeters(listener: (meters: Meters) => void): () => void;
  exportAudio(request: ExportAudioRequest): Promise<ExportStartResult>;
  cancelExport(): Promise<void>;
  exportMidi(request: ExportMidiRequest): Promise<ExportResult>;
  onExportProgress(listener: (progress: ExportProgress) => void): () => void;
  onExportDone(listener: (result: ExportResult) => void): () => void;
  provideProjectState(requestId: number, ui: Record<string, unknown>): Promise<void>;
  setProjectDirty(dirty: boolean): Promise<void>;
  projectCommand(command: ProjectCommand): Promise<void>;
  onProjectStateRequest(listener: (request: ProjectStateRequest) => void): () => void;
  onProjectLoaded(listener: (project: ProjectLoaded) => void): () => void;
  onProjectSaved(listener: (saved: ProjectSaved) => void): () => void;
  onProjectInfo(listener: (info: ProjectInfo) => void): () => void;
}
