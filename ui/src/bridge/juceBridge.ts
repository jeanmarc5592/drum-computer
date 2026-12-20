import { getNativeFunction } from '@juce-framework/webview';
import type { Bridge } from './bridge';
import { engineEvents, isEngineInfo, isPingResult, nativeFunctions } from './messages';

/** Bridge to the C++ app through JUCE's WebBrowserComponent (see app/src/MainComponent.cpp). */
export function createJuceBridge(): Bridge {
  const ping = getNativeFunction(nativeFunctions.ping);
  const uiReady = getNativeFunction(nativeFunctions.uiReady);

  return {
    async ping(message) {
      const result = await ping(message);
      if (!isPingResult(result)) throw new Error('Unexpected ping reply from the engine');
      return result;
    },

    async notifyUiReady() {
      await uiReady();
    },

    onEngineInfo(listener) {
      const handle = window.__JUCE__.backend.addEventListener(
        engineEvents.engineInfo,
        (payload) => {
          if (isEngineInfo(payload)) listener(payload);
        },
      );
      return () => {
        window.__JUCE__.backend.removeEventListener(handle);
      };
    },
  };
}
