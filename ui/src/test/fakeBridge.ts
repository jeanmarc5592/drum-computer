import type { Bridge } from '../bridge/bridge';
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
} from '../bridge/messages';

/** In-memory Bridge for tests: records calls and lets tests emit engine events. */
export class FakeBridge implements Bridge {
  pingMessages: string[] = [];
  uiReadyCalls = 0;
  chooseKitCalls = 0;
  openAudioSettingsCalls = 0;
  padHits: { note: number; velocity: number }[] = [];
  chooseGrooveCalls = 0;
  transportUpdates: TransportUpdate[] = [];
  patterns: Pattern[] = [];
  saveGrooveCalls = 0;

  pingResult: PingResult | Error = { ok: true, reply: 'pong', echo: '' };
  uiReadyError: Error | null = null;
  chooseKitResult: ChooseKitResult | Error = { ok: true, cancelled: false };
  triggerPadResult: TriggerPadResult | Error = { ok: true };
  openAudioSettingsError: Error | null = null;
  chooseGrooveResult: ChooseGrooveResult | Error = { ok: true, cancelled: false };
  updateTransportResult: UpdateTransportResult | Error = { ok: true };
  setPatternResult: SetPatternResult | Error = { ok: true };
  saveGrooveResult: SaveGrooveResult | Error = { ok: true, cancelled: false };

  private engineInfoListeners = new Set<(info: EngineInfo) => void>();
  private kitStateListeners = new Set<(state: KitState) => void>();
  private grooveStateListeners = new Set<(state: GrooveState) => void>();
  private transportStateListeners = new Set<(state: TransportState) => void>();
  private playheadListeners = new Set<(playhead: Playhead) => void>();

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
      this.playheadListeners.size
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
