// The single place that defines the messages between C++ (app/src/MainComponent.cpp) and JS.

/** Native functions registered with WebBrowserComponent::Options::withNativeFunction. */
export const nativeFunctions = {
  ping: 'ping',
  uiReady: 'uiReady',
} as const;

/** Events emitted with WebBrowserComponent::emitEventIfBrowserIsVisible. */
export const engineEvents = {
  engineInfo: 'engineInfo',
} as const;

export type PingResult = { ok: true; reply: string; echo: string } | { ok: false; error: string };

export interface EngineInfo {
  appVersion: string;
  juceVersion: string;
}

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
