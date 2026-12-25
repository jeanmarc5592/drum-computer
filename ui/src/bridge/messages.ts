// The single place that defines the messages between C++ and JS. The C++ mirror is
// engine/include/dc/engine/bridge/BridgeMessages.h; keep both in sync.

/** Native functions registered with WebBrowserComponent::Options::withNativeFunction. */
export const nativeFunctions = {
  ping: 'ping',
  uiReady: 'uiReady',
  chooseKit: 'chooseKit',
  triggerPad: 'triggerPad',
  openAudioSettings: 'openAudioSettings',
  chooseGroove: 'chooseGroove',
  updateTransport: 'updateTransport',
  setPattern: 'setPattern',
  saveGroove: 'saveGroove',
  previewGroove: 'previewGroove',
  stopPreview: 'stopPreview',
  useGroove: 'useGroove',
  importGrooves: 'importGrooves',
  renameGroove: 'renameGroove',
  removeGroove: 'removeGroove',
  setSong: 'setSong',
  setPlaySource: 'setPlaySource',
  setSongPosition: 'setSongPosition',
  readLibraryGroove: 'readLibraryGroove',
  setMixer: 'setMixer',
  exportAudio: 'exportAudio',
  cancelExport: 'cancelExport',
  exportMidi: 'exportMidi',
  provideProjectState: 'provideProjectState',
  setProjectDirty: 'setProjectDirty',
  projectCommand: 'projectCommand',
  choosePadSample: 'choosePadSample',
  clearPadSample: 'clearPadSample',
} as const;

/** Events emitted with WebBrowserComponent::emitEventIfBrowserIsVisible. */
export const engineEvents = {
  engineInfo: 'engineInfo',
  kitState: 'kitState',
  grooveState: 'grooveState',
  transportState: 'transportState',
  playhead: 'playhead',
  grooveLibrary: 'grooveLibrary',
  libraryPreview: 'libraryPreview',
  meters: 'meters',
  exportProgress: 'exportProgress',
  exportDone: 'exportDone',
  projectStateRequest: 'projectStateRequest',
  projectLoaded: 'projectLoaded',
  projectSaved: 'projectSaved',
  projectInfo: 'projectInfo',
} as const;

export type PingResult = { ok: true; reply: string; echo: string } | { ok: false; error: string };

export interface EngineInfo {
  appVersion: string;
  juceVersion: string;
}

export type KitStatus = 'idle' | 'loading' | 'ready' | 'error';

export type PadSampleStatus = 'loading' | 'ready' | 'missing' | 'error';

/** A sample file on a pad (docs/PLAN_M7.md). While it loads, the pad plays what it played before;
    a missing or failed sample leaves the kit's sound on the pad. */
export interface PadSampleState {
  note: number;
  /** The file name without its extension. */
  name: string;
  status: PadSampleStatus;
  path: string;
  error: string;
}

/** The kit as the engine sees it. While loading and after an error, the previous kit (if any)
    keeps playing, so availableNotes still describes it. */
export interface KitState {
  status: KitStatus;
  /** The kit loaded, being loaded or that failed to load. */
  kitName: string;
  /** 0–1 while loading. */
  progress: number;
  /** Notes the playing kit has regions for, ascending. */
  availableNotes: number[];
  /** At most 50, plus one line that counts the rest. */
  warnings: string[];
  error: string;
  /** Ascending by note. */
  padSamples: PadSampleState[];
}

export type ChooseKitResult = { ok: true; cancelled: boolean } | { ok: false; error: string };

export type TriggerPadResult = { ok: true } | { ok: false; error: string };

export type ChoosePadSampleResult = ChooseKitResult;

export type ClearPadSampleResult = { ok: true } | { ok: false; error: string };

export type GrooveStatus = 'idle' | 'ready' | 'error';

export interface PatternHit {
  /** 960 ticks per quarter note, from the start of the pattern. */
  tick: number;
  note: number;
  velocity: number;
}

/** The groove as the engine sees it. After an error the previous groove (if any) stays. */
export interface GrooveState {
  status: GrooveStatus;
  /** The groove loaded or that failed to load. */
  name: string;
  /** Length in bars of the file's time signature. */
  bars: number;
  /** Every note the groove plays, ascending. */
  notes: number[];
  /** At most 50, plus one line that counts the rest. */
  warnings: string[];
  error: string;
  /** Sorted by tick. */
  hits: PatternHit[];
  lengthInTicks: number;
  timeSignature: TimeSignature;
  /** Changed in the editor since it was loaded or saved. */
  edited: boolean;
}

export interface TimeSignature {
  numerator: number;
  denominator: number;
}

export interface TransportState {
  playing: boolean;
  countingIn: boolean;
  bpm: number;
  timeSignature: TimeSignature;
  loop: boolean;
  metronome: boolean;
  countIn: boolean;
  /** Linear gain 0–1. */
  grooveVolume: number;
  /** Linear gain 0–1. */
  metronomeVolume: number;
  /** 0–1; at 1 hits move by up to ±20 ms. */
  humanizeTiming: number;
  /** 0–1; at 1 velocities vary by up to ±20 %. */
  humanizeVelocity: number;
}

/** A hit the engine played, for the pads to light up. */
export interface PlayedHit {
  note: number;
  velocity: number;
}

/** Zero-based bar (within the groove, or of the song) and beat; sent 30 times a second while
    playing. */
export interface Playhead {
  playing: boolean;
  countingIn: boolean;
  bar: number;
  beat: number;
  /** Position within the groove's loop pass or the song; negative during the count-in. */
  tick: number;
  /** The hits played since the last event. */
  hits?: PlayedHit[];
}

/** The argument of setPattern: the whole pattern the editor shows. */
export interface Pattern {
  name: string;
  /** Sorted by tick, each before lengthInTicks. */
  hits: PatternHit[];
  /** Whole bars of timeSignature. */
  lengthInTicks: number;
  timeSignature: TimeSignature;
}

/** The argument of updateTransport: each field changes only that setting. playing: true starts
    from the beginning, false stops. */
export type TransportUpdate = Partial<Omit<TransportState, 'countingIn'>>;

export type ChooseGrooveResult = { ok: true; cancelled: boolean } | { ok: false; error: string };

export type UpdateTransportResult = { ok: true } | { ok: false; error: string };

export type SetPatternResult = { ok: true } | { ok: false; error: string };

export type SaveGrooveResult = { ok: true; cancelled: boolean } | { ok: false; error: string };

export type GrooveSource = 'own' | 'magenta' | 'user';

/** One groove of the library (docs/PLAN_M4.md). */
export interface LibraryGroove {
  id: string;
  name: string;
  style: string;
  part: string;
  /** The groove's own tempo; previews play in the current tempo. */
  bpm: number;
  timeSignature: TimeSignature;
  bars: number;
  source: GrooveSource;
}

/** The grooveLibrary event: shipped grooves first, then My grooves. */
export interface GrooveLibrary {
  grooves: LibraryGroove[];
  /** Problems found while loading the indexes; at most 50, plus one line that counts the rest. */
  problems: string[];
}

/** The libraryPreview event: the groove being previewed, or an empty id. */
export interface LibraryPreview {
  id: string;
}

/** The argument of importGrooves. */
export interface ImportRequest {
  style: string;
  part: string;
}

export type ImportGroovesResult =
  | { ok: true; cancelled: boolean; imported: number; errors: string[] }
  | { ok: false; error: string };

export type LibraryActionResult = { ok: true } | { ok: false; error: string };

/** What Play plays: the editor's pattern or the arranger's song (docs/PLAN_M5.md). */
export type PlaySource = 'pattern' | 'song';

/** A clip as the engine plays it: its own copy of a groove, looped until lengthBars is full. */
export interface EngineClip {
  /** Zero-based. */
  startBar: number;
  lengthBars: number;
  groove: Pattern;
  /** Replaces the clip's last bars. */
  fill: Pattern | null;
  crashOnDownbeat: boolean;
}

export interface TempoChange {
  /** Zero-based. */
  bar: number;
  bpm: number;
}

/** Bars from startBar up to, not including, endBar. */
export interface BarRange {
  startBar: number;
  endBar: number;
}

/** The argument of setSong: what the engine needs to play the song. Clips are sorted and never
    overlap; tempo changes are sorted, one per bar at most, and the first is at bar 0. */
export interface EngineSong {
  clips: EngineClip[];
  tempoChanges: TempoChange[];
  loopRange: BarRange | null;
}

export type SongActionResult = { ok: true } | { ok: false; error: string };

/** The mixer's kit pieces, in the order of the engine's channels (dc::MixerChannel). */
export const mixerChannelNames = [
  'Kick',
  'Snare',
  'Hi-hat',
  'Tom 1',
  'Tom 2',
  'Floor tom',
  'Crash 1',
  'Crash 2',
  'Ride',
  'China',
] as const;

/** Ranges of the mixer (docs/PLAN_M6.md): a fader at minDb or below is silent. */
export const mixerLimits = { minDb: -100, maxDb: 6, maxPan: 100 } as const;

export interface MixerChannelSettings {
  gainDb: number;
  pan: number; // -100 (left) … 100 (right)
  mute: boolean;
  solo: boolean;
}

/** The mixer as setMixer takes it and projects store it. */
export interface EngineMixer {
  channels: MixerChannelSettings[]; // one per mixerChannelNames entry
  masterGainDb: number;
  limiter: boolean;
}

export type MixerActionResult = { ok: true } | { ok: false; error: string };

/** Linear peaks since the last meters event. */
export interface Meters {
  channels: number[];
  master: number;
  limiterGain: number; // the smallest gain the limiter applied, 1 when it did nothing
}

/** What an export plays (docs/PLAN_M6.md): the song, all of it or a range of bars, or the
    editor's pattern repeated a number of times. */
export interface ExportSourceRequest {
  source: 'song' | 'pattern';
  range: BarRange | null;
  repeats: number; // 1 … exportLimits.maxRepeats
}

export const exportLimits = {
  maxRepeats: 64,
  sampleRates: [44100, 48000, 96000],
  bitDepths: [16, 24, 32],
} as const;

export type ExportSampleRate = (typeof exportLimits.sampleRates)[number];
export type ExportBitDepth = (typeof exportLimits.bitDepths)[number];

export interface ExportAudioRequest extends ExportSourceRequest {
  sampleRate: ExportSampleRate;
  bitDepth: ExportBitDepth;
}

export interface ExportMidiRequest extends ExportSourceRequest {
  humanize: boolean;
}

/** The reply of exportAudio once the file is chosen: the export then runs in the background. */
export type ExportStartResult = { ok: true; cancelled: boolean } | { ok: false; error: string };

export interface ExportProgress {
  fraction: number;
}

/** The exportDone event and the reply of exportMidi. */
export type ExportResult =
  | { ok: true; cancelled: boolean; path: string }
  | { ok: true; cancelled: true }
  | { ok: false; error: string };

/** The File menu commands; the UI forwards their shortcuts, which the WebView takes first. */
export type ProjectCommand = 'new' | 'open' | 'save' | 'saveAs';

/** The app asks for the UI's part of the project; the UI answers with provideProjectState. */
export interface ProjectStateRequest {
  requestId: number;
}

/** A project was opened or started: the UI's part (checked by the UI; empty for a new project),
    the mixer, and the kit the project names when it could not be found. */
export interface ProjectLoaded {
  ui: Record<string, unknown>;
  mixer: EngineMixer;
  missingKit: string | null;
}

/** The state sent with this request is now on disk. */
export interface ProjectSaved {
  requestId: number;
}

export interface ProjectInfo {
  name: string;
  path: string; // empty before the first save
  dirty: boolean;
}

/** The reply of readLibraryGroove: a copy of the groove for a clip or a fill. */
export type ReadLibraryGrooveResult = { ok: true; pattern: Pattern } | { ok: false; error: string };

/** The song parts a groove can be filed under, in song order. */
export const songParts = [
  'Intro',
  'Verse',
  'Chorus',
  'Bridge',
  'Breakdown',
  'Fill',
  'Ending',
] as const;

/** Limits the engine enforces for library names (docs/PLAN_M4.md). */
export const libraryLimits = {
  maxStyleLength: 40,
  maxNameLength: 100,
} as const;

/** Limits the engine enforces for one pattern (docs/PLAN_M3.md). */
export const patternLimits = {
  maxBars: 64,
  maxHits: 20000,
  ticksPerQuarterNote: 960,
} as const;

/** Limits the engine enforces for one song (docs/PLAN_M5.md). */
export const songLimits = {
  maxBars: 1000,
  maxClipBars: 256,
  maxHits: 400000,
  maxTempoChanges: 500,
} as const;

/** Ranges the engine accepts (see docs/PLAN_M2.md). */
export const transportLimits = {
  minBpm: 20,
  maxBpm: 300,
  maxNumerator: 16,
  denominators: [2, 4, 8, 16],
} as const;

const kitStatuses: readonly string[] = ['idle', 'loading', 'ready', 'error'] satisfies KitStatus[];
const grooveStatuses: readonly string[] = ['idle', 'ready', 'error'] satisfies GrooveStatus[];

function isRecord(value: unknown): value is Record<string, unknown> {
  return typeof value === 'object' && value !== null;
}

/** Data from C++ is untrusted until checked. */
export function isPingResult(value: unknown): value is PingResult {
  if (!isRecord(value)) return false;
  if (value['ok'] === true)
    return typeof value['reply'] === 'string' && typeof value['echo'] === 'string';
  return value['ok'] === false && typeof value['error'] === 'string';
}

export function isEngineInfo(value: unknown): value is EngineInfo {
  return (
    isRecord(value) &&
    typeof value['appVersion'] === 'string' &&
    typeof value['juceVersion'] === 'string'
  );
}

function isArrayOf<T>(value: unknown, check: (item: unknown) => item is T): value is T[] {
  return Array.isArray(value) && value.every(check);
}

function isNumber(value: unknown): value is number {
  return typeof value === 'number';
}

function isString(value: unknown): value is string {
  return typeof value === 'string';
}

const padSampleStatuses: readonly string[] = [
  'loading',
  'ready',
  'missing',
  'error',
] satisfies PadSampleStatus[];

export function isPadSampleState(value: unknown): value is PadSampleState {
  return (
    isRecord(value) &&
    isNumber(value['note']) &&
    isString(value['name']) &&
    typeof value['status'] === 'string' &&
    padSampleStatuses.includes(value['status']) &&
    isString(value['path']) &&
    isString(value['error'])
  );
}

export function isKitState(value: unknown): value is KitState {
  return (
    isRecord(value) &&
    typeof value['status'] === 'string' &&
    kitStatuses.includes(value['status']) &&
    isString(value['kitName']) &&
    isNumber(value['progress']) &&
    isArrayOf(value['availableNotes'], isNumber) &&
    isArrayOf(value['warnings'], isString) &&
    isString(value['error']) &&
    isArrayOf(value['padSamples'], isPadSampleState)
  );
}

export function isChooseKitResult(value: unknown): value is ChooseKitResult {
  if (!isRecord(value)) return false;
  if (value['ok'] === true) return typeof value['cancelled'] === 'boolean';
  return value['ok'] === false && isString(value['error']);
}

export function isTriggerPadResult(value: unknown): value is TriggerPadResult {
  if (!isRecord(value)) return false;
  return value['ok'] === true || (value['ok'] === false && isString(value['error']));
}

function isBoolean(value: unknown): value is boolean {
  return typeof value === 'boolean';
}

function isOkOrError(value: unknown): value is { ok: true } | { ok: false; error: string } {
  if (!isRecord(value)) return false;
  return value['ok'] === true || (value['ok'] === false && isString(value['error']));
}

function isTimeSignature(value: unknown): value is TimeSignature {
  return isRecord(value) && isNumber(value['numerator']) && isNumber(value['denominator']);
}

function isPatternHit(value: unknown): value is PatternHit {
  return (
    isRecord(value) &&
    isNumber(value['tick']) &&
    isNumber(value['note']) &&
    isNumber(value['velocity'])
  );
}

export function isGrooveState(value: unknown): value is GrooveState {
  return (
    isRecord(value) &&
    typeof value['status'] === 'string' &&
    grooveStatuses.includes(value['status']) &&
    isString(value['name']) &&
    isNumber(value['bars']) &&
    isArrayOf(value['notes'], isNumber) &&
    isArrayOf(value['warnings'], isString) &&
    isString(value['error']) &&
    isArrayOf(value['hits'], isPatternHit) &&
    isNumber(value['lengthInTicks']) &&
    isTimeSignature(value['timeSignature']) &&
    isBoolean(value['edited'])
  );
}

export function isTransportState(value: unknown): value is TransportState {
  return (
    isRecord(value) &&
    isBoolean(value['playing']) &&
    isBoolean(value['countingIn']) &&
    isNumber(value['bpm']) &&
    isTimeSignature(value['timeSignature']) &&
    isBoolean(value['loop']) &&
    isBoolean(value['metronome']) &&
    isBoolean(value['countIn']) &&
    isNumber(value['grooveVolume']) &&
    isNumber(value['metronomeVolume']) &&
    isNumber(value['humanizeTiming']) &&
    isNumber(value['humanizeVelocity'])
  );
}

function isPlayedHit(value: unknown): value is PlayedHit {
  return isRecord(value) && isNumber(value['note']) && isNumber(value['velocity']);
}

export function isPlayhead(value: unknown): value is Playhead {
  return (
    isRecord(value) &&
    isBoolean(value['playing']) &&
    isBoolean(value['countingIn']) &&
    isNumber(value['bar']) &&
    isNumber(value['beat']) &&
    isNumber(value['tick']) &&
    (value['hits'] === undefined || isArrayOf(value['hits'], isPlayedHit))
  );
}

export function isSongActionResult(value: unknown): value is SongActionResult {
  return isOkOrError(value);
}

export function isPattern(value: unknown): value is Pattern {
  return (
    isRecord(value) &&
    isString(value['name']) &&
    isArrayOf(value['hits'], isPatternHit) &&
    isNumber(value['lengthInTicks']) &&
    isTimeSignature(value['timeSignature'])
  );
}

export function isMixerActionResult(value: unknown): value is MixerActionResult {
  return isOkOrError(value);
}

export function isExportStartResult(value: unknown): value is ExportStartResult {
  if (!isRecord(value)) return false;
  if (value['ok'] === false) return isString(value['error']);
  return value['ok'] === true && isBoolean(value['cancelled']);
}

export function isExportProgress(value: unknown): value is ExportProgress {
  return isRecord(value) && isNumber(value['fraction']);
}

export function isExportResult(value: unknown): value is ExportResult {
  if (!isRecord(value)) return false;
  if (value['ok'] === false) return isString(value['error']);
  if (value['ok'] !== true || !isBoolean(value['cancelled'])) return false;
  return value['cancelled'] || isString(value['path']);
}

function isMixerChannelSettings(value: unknown): value is MixerChannelSettings {
  return (
    isRecord(value) &&
    isNumber(value['gainDb']) &&
    isNumber(value['pan']) &&
    isBoolean(value['mute']) &&
    isBoolean(value['solo'])
  );
}

export function isEngineMixer(value: unknown): value is EngineMixer {
  return (
    isRecord(value) &&
    Array.isArray(value['channels']) &&
    value['channels'].length === mixerChannelNames.length &&
    value['channels'].every(isMixerChannelSettings) &&
    isNumber(value['masterGainDb']) &&
    isBoolean(value['limiter'])
  );
}

export function isProjectStateRequest(value: unknown): value is ProjectStateRequest {
  return isRecord(value) && isNumber(value['requestId']);
}

export function isProjectSaved(value: unknown): value is ProjectSaved {
  return isProjectStateRequest(value);
}

export function isProjectLoaded(value: unknown): value is ProjectLoaded {
  return (
    isRecord(value) &&
    isRecord(value['ui']) &&
    isEngineMixer(value['mixer']) &&
    (value['missingKit'] === null ||
      value['missingKit'] === undefined ||
      isString(value['missingKit']))
  );
}

export function isProjectInfo(value: unknown): value is ProjectInfo {
  return (
    isRecord(value) &&
    isString(value['name']) &&
    isString(value['path']) &&
    isBoolean(value['dirty'])
  );
}

export function isMeters(value: unknown): value is Meters {
  return (
    isRecord(value) &&
    isArrayOf(value['channels'], isNumber) &&
    value['channels'].length === mixerChannelNames.length &&
    isNumber(value['master']) &&
    isNumber(value['limiterGain'])
  );
}

export function isReadLibraryGrooveResult(value: unknown): value is ReadLibraryGrooveResult {
  if (!isRecord(value)) return false;
  if (value['ok'] === true) return isPattern(value['pattern']);
  return value['ok'] === false && isString(value['error']);
}

export function isChooseGrooveResult(value: unknown): value is ChooseGrooveResult {
  return isChooseKitResult(value);
}

export function isUpdateTransportResult(value: unknown): value is UpdateTransportResult {
  return isOkOrError(value);
}

export function isSetPatternResult(value: unknown): value is SetPatternResult {
  return isOkOrError(value);
}

export function isSaveGrooveResult(value: unknown): value is SaveGrooveResult {
  return isChooseKitResult(value);
}

const grooveSources: readonly string[] = ['own', 'magenta', 'user'] satisfies GrooveSource[];

function isLibraryGroove(value: unknown): value is LibraryGroove {
  return (
    isRecord(value) &&
    isString(value['id']) &&
    isString(value['name']) &&
    isString(value['style']) &&
    isString(value['part']) &&
    isNumber(value['bpm']) &&
    isTimeSignature(value['timeSignature']) &&
    isNumber(value['bars']) &&
    typeof value['source'] === 'string' &&
    grooveSources.includes(value['source'])
  );
}

export function isGrooveLibrary(value: unknown): value is GrooveLibrary {
  return (
    isRecord(value) &&
    isArrayOf(value['grooves'], isLibraryGroove) &&
    isArrayOf(value['problems'], isString)
  );
}

export function isLibraryPreview(value: unknown): value is LibraryPreview {
  return isRecord(value) && isString(value['id']);
}

export function isImportGroovesResult(value: unknown): value is ImportGroovesResult {
  if (!isRecord(value)) return false;
  if (value['ok'] === true)
    return (
      isBoolean(value['cancelled']) &&
      isNumber(value['imported']) &&
      isArrayOf(value['errors'], isString)
    );
  return value['ok'] === false && isString(value['error']);
}

export function isLibraryActionResult(value: unknown): value is LibraryActionResult {
  return isOkOrError(value);
}
