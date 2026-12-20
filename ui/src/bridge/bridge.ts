import type { EngineInfo, PingResult } from './messages';

/** Everything the UI may ask of the C++ engine. Tests use a fake implementation. */
export interface Bridge {
  ping(message: string): Promise<PingResult>;
  notifyUiReady(): Promise<void>;
  onEngineInfo(listener: (info: EngineInfo) => void): () => void;
}
