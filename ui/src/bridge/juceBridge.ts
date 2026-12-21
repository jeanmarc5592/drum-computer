import { getNativeFunction } from '@juce-framework/webview';
import type { Bridge } from './bridge';
import {
  engineEvents,
  isChooseGrooveResult,
  isChooseKitResult,
  isEngineInfo,
  isGrooveState,
  isKitState,
  isPingResult,
  isPlayhead,
  isSaveGrooveResult,
  isSetPatternResult,
  isTransportState,
  isTriggerPadResult,
  isUpdateTransportResult,
  nativeFunctions,
} from './messages';

function listen<T>(
  event: string,
  isPayload: (value: unknown) => value is T,
  listener: (payload: T) => void,
): () => void {
  const handle = window.__JUCE__.backend.addEventListener(event, (payload) => {
    if (isPayload(payload)) listener(payload);
  });
  return () => {
    window.__JUCE__.backend.removeEventListener(handle);
  };
}

/** Bridge to the C++ app through JUCE's WebBrowserComponent (see app/src/MainComponent.cpp). */
export function createJuceBridge(): Bridge {
  const ping = getNativeFunction(nativeFunctions.ping);
  const uiReady = getNativeFunction(nativeFunctions.uiReady);
  const chooseKit = getNativeFunction(nativeFunctions.chooseKit);
  const triggerPad = getNativeFunction(nativeFunctions.triggerPad);
  const openAudioSettings = getNativeFunction(nativeFunctions.openAudioSettings);
  const chooseGroove = getNativeFunction(nativeFunctions.chooseGroove);
  const updateTransport = getNativeFunction(nativeFunctions.updateTransport);
  const setPattern = getNativeFunction(nativeFunctions.setPattern);
  const saveGroove = getNativeFunction(nativeFunctions.saveGroove);

  return {
    async ping(message) {
      const result = await ping(message);
      if (!isPingResult(result)) throw new Error('Unexpected ping reply from the engine');
      return result;
    },

    async notifyUiReady() {
      await uiReady();
    },

    async chooseKit() {
      const result = await chooseKit();
      if (!isChooseKitResult(result)) throw new Error('Unexpected chooseKit reply from the engine');
      return result;
    },

    async triggerPad(note, velocity) {
      const result = await triggerPad(note, velocity);
      if (!isTriggerPadResult(result))
        throw new Error('Unexpected triggerPad reply from the engine');
      return result;
    },

    async openAudioSettings() {
      await openAudioSettings();
    },

    onEngineInfo(listener) {
      return listen(engineEvents.engineInfo, isEngineInfo, listener);
    },

    onKitState(listener) {
      return listen(engineEvents.kitState, isKitState, listener);
    },

    async chooseGroove() {
      const result = await chooseGroove();
      if (!isChooseGrooveResult(result))
        throw new Error('Unexpected chooseGroove reply from the engine');
      return result;
    },

    async updateTransport(update) {
      const result = await updateTransport(update);
      if (!isUpdateTransportResult(result))
        throw new Error('Unexpected updateTransport reply from the engine');
      return result;
    },

    onGrooveState(listener) {
      return listen(engineEvents.grooveState, isGrooveState, listener);
    },

    onTransportState(listener) {
      return listen(engineEvents.transportState, isTransportState, listener);
    },

    onPlayhead(listener) {
      return listen(engineEvents.playhead, isPlayhead, listener);
    },

    async setPattern(pattern) {
      const result = await setPattern(pattern);
      if (!isSetPatternResult(result))
        throw new Error('Unexpected setPattern reply from the engine');
      return result;
    },

    async saveGroove() {
      const result = await saveGroove();
      if (!isSaveGrooveResult(result))
        throw new Error('Unexpected saveGroove reply from the engine');
      return result;
    },
  };
}
