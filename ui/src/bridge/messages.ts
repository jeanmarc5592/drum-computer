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
} as const;

/** Events emitted with WebBrowserComponent::emitEventIfBrowserIsVisible. */
export const engineEvents = {
  engineInfo: 'engineInfo',
  kitState: 'kitState',
  grooveState: 'grooveState',
  transportState: 'transportState',
  playhead: 'playhead',
} as const;

export type PingResult = { ok: true; reply: string; echo: string } | { ok: false; error: string };

export interface EngineInfo {
  appVersion: string;
  juceVersion: string;
}

export type KitStatus = 'idle' | 'loading' | 'ready' | 'error';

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
}

export type ChooseKitResult = { ok: true; cancelled: boolean } | { ok: false; error: string };

export type TriggerPadResult = { ok: true } | { ok: false; error: string };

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

/** Zero-based bar (within the groove) and beat; sent 30 times a second while playing. */
export interface Playhead {
  playing: boolean;
  countingIn: boolean;
  bar: number;
  beat: number;
  /** Position within the groove's loop pass; negative during the count-in. */
  tick: number;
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

/** Limits the engine enforces for one pattern (docs/PLAN_M3.md). */
export const patternLimits = {
  maxBars: 64,
  maxHits: 20000,
  ticksPerQuarterNote: 960,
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

export function isKitState(value: unknown): value is KitState {
  return (
    isRecord(value) &&
    typeof value['status'] === 'string' &&
    kitStatuses.includes(value['status']) &&
    isString(value['kitName']) &&
    isNumber(value['progress']) &&
    isArrayOf(value['availableNotes'], isNumber) &&
    isArrayOf(value['warnings'], isString) &&
    isString(value['error'])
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

export function isPlayhead(value: unknown): value is Playhead {
  return (
    isRecord(value) &&
    isBoolean(value['playing']) &&
    isBoolean(value['countingIn']) &&
    isNumber(value['bar']) &&
    isNumber(value['beat']) &&
    isNumber(value['tick'])
  );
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
