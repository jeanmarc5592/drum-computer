import type { Bridge } from '../bridge/bridge';
import type { EngineInfo, PingResult } from '../bridge/messages';

/** In-memory Bridge for tests: records calls and lets tests emit engine events. */
export class FakeBridge implements Bridge {
  pingMessages: string[] = [];
  uiReadyCalls = 0;
  pingResult: PingResult | Error = { ok: true, reply: 'pong', echo: '' };
  uiReadyError: Error | null = null;
  private engineInfoListeners = new Set<(info: EngineInfo) => void>();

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

  onEngineInfo(listener: (info: EngineInfo) => void): () => void {
    this.engineInfoListeners.add(listener);
    return () => {
      this.engineInfoListeners.delete(listener);
    };
  }

  emitEngineInfo(info: EngineInfo): void {
    this.engineInfoListeners.forEach((listener) => {
      listener(info);
    });
  }

  get listenerCount(): number {
    return this.engineInfoListeners.size;
  }
}
