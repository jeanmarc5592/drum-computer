import type {
  ChooseGrooveResult,
  ChooseKitResult,
  EngineInfo,
  GrooveState,
  KitState,
  Pattern,
  PingResult,
  Playhead,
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
}
