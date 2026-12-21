import type {
  ChooseKitResult,
  EngineInfo,
  KitState,
  PingResult,
  TriggerPadResult,
} from './messages';

/** Everything the UI may ask of the C++ engine. Tests use a fake implementation. */
export interface Bridge {
  ping(message: string): Promise<PingResult>;
  notifyUiReady(): Promise<void>;
  chooseKit(): Promise<ChooseKitResult>;
  triggerPad(note: number, velocity: number): Promise<TriggerPadResult>;
  openAudioSettings(): Promise<void>;
  onEngineInfo(listener: (info: EngineInfo) => void): () => void;
  onKitState(listener: (state: KitState) => void): () => void;
}
