// The single place that defines the messages between C++ and JS. The C++ mirror is
// engine/include/dc/engine/bridge/BridgeMessages.h; keep both in sync.

/** Native functions registered with WebBrowserComponent::Options::withNativeFunction. */
export const nativeFunctions = {
  ping: 'ping',
  uiReady: 'uiReady',
  chooseKit: 'chooseKit',
  triggerPad: 'triggerPad',
  openAudioSettings: 'openAudioSettings',
} as const;

/** Events emitted with WebBrowserComponent::emitEventIfBrowserIsVisible. */
export const engineEvents = {
  engineInfo: 'engineInfo',
  kitState: 'kitState',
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

const kitStatuses: readonly string[] = ['idle', 'loading', 'ready', 'error'] satisfies KitStatus[];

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
