import { getNativeFunction } from '@juce-framework/webview';
import type { Bridge } from './bridge';
import {
  engineEvents,
  isChooseGrooveResult,
  isChooseKitResult,
  isEngineInfo,
  isGrooveLibrary,
  isGrooveState,
  isImportGroovesResult,
  isLibraryActionResult,
  isLibraryPreview,
  isKitState,
  isPingResult,
  isPlayhead,
  isSaveGrooveResult,
  isSetPatternResult,
  isSongActionResult,
  isReadLibraryGrooveResult,
  isMixerActionResult,
  isMeters,
  isExportStartResult,
  isExportProgress,
  isExportResult,
  isProjectInfo,
  isProjectLoaded,
  isProjectSaved,
  isProjectStateRequest,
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
  const previewGroove = getNativeFunction(nativeFunctions.previewGroove);
  const stopPreview = getNativeFunction(nativeFunctions.stopPreview);
  const useGroove = getNativeFunction(nativeFunctions.useGroove);
  const importGrooves = getNativeFunction(nativeFunctions.importGrooves);
  const renameGroove = getNativeFunction(nativeFunctions.renameGroove);
  const removeGroove = getNativeFunction(nativeFunctions.removeGroove);
  const setSong = getNativeFunction(nativeFunctions.setSong);
  const setPlaySource = getNativeFunction(nativeFunctions.setPlaySource);
  const setSongPosition = getNativeFunction(nativeFunctions.setSongPosition);
  const readLibraryGroove = getNativeFunction(nativeFunctions.readLibraryGroove);
  const setMixer = getNativeFunction(nativeFunctions.setMixer);
  const exportAudio = getNativeFunction(nativeFunctions.exportAudio);
  const cancelExport = getNativeFunction(nativeFunctions.cancelExport);
  const exportMidi = getNativeFunction(nativeFunctions.exportMidi);
  const provideProjectState = getNativeFunction(nativeFunctions.provideProjectState);
  const setProjectDirty = getNativeFunction(nativeFunctions.setProjectDirty);
  const projectCommand = getNativeFunction(nativeFunctions.projectCommand);
  const choosePadSample = getNativeFunction(nativeFunctions.choosePadSample);
  const clearPadSample = getNativeFunction(nativeFunctions.clearPadSample);

  const libraryAction = async (name: string, reply: unknown) => {
    const result = await reply;
    if (!isLibraryActionResult(result)) throw new Error(`Unexpected ${name} reply from the engine`);
    return result;
  };

  const songAction = async (name: string, reply: unknown) => {
    const result = await reply;
    if (!isSongActionResult(result)) throw new Error(`Unexpected ${name} reply from the engine`);
    return result;
  };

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

    async choosePadSample(note) {
      const result = await choosePadSample(note);
      if (!isChooseKitResult(result))
        throw new Error('Unexpected choosePadSample reply from the engine');
      return result;
    },

    async clearPadSample(note) {
      const result = await clearPadSample(note);
      if (!isTriggerPadResult(result))
        throw new Error('Unexpected clearPadSample reply from the engine');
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

    previewGroove(id) {
      return libraryAction('previewGroove', previewGroove(id));
    },

    stopPreview() {
      return libraryAction('stopPreview', stopPreview());
    },

    useGroove(id) {
      return libraryAction('useGroove', useGroove(id));
    },

    async importGrooves(request) {
      const result = await importGrooves(request);
      if (!isImportGroovesResult(result))
        throw new Error('Unexpected importGrooves reply from the engine');
      return result;
    },

    renameGroove(id, name) {
      return libraryAction('renameGroove', renameGroove({ id, name }));
    },

    removeGroove(id) {
      return libraryAction('removeGroove', removeGroove(id));
    },

    onGrooveLibrary(listener) {
      return listen(engineEvents.grooveLibrary, isGrooveLibrary, listener);
    },

    onLibraryPreview(listener) {
      return listen(engineEvents.libraryPreview, isLibraryPreview, listener);
    },

    setSong(song) {
      return songAction('setSong', setSong(song));
    },

    setPlaySource(source) {
      return songAction('setPlaySource', setPlaySource(source));
    },

    setSongPosition(bar) {
      return songAction('setSongPosition', setSongPosition(bar));
    },

    async readLibraryGroove(id) {
      const result = await readLibraryGroove(id);
      if (!isReadLibraryGrooveResult(result))
        throw new Error('Unexpected readLibraryGroove reply from the engine');
      return result;
    },

    async setMixer(mixer) {
      const result = await setMixer(mixer);
      if (!isMixerActionResult(result))
        throw new Error('Unexpected setMixer reply from the engine');
      return result;
    },

    onMeters(listener) {
      return listen(engineEvents.meters, isMeters, listener);
    },

    async exportAudio(request) {
      const result = await exportAudio(request);
      if (!isExportStartResult(result))
        throw new Error('Unexpected exportAudio reply from the engine');
      return result;
    },

    async cancelExport() {
      await cancelExport();
    },

    async exportMidi(request) {
      const result = await exportMidi(request);
      if (!isExportResult(result)) throw new Error('Unexpected exportMidi reply from the engine');
      return result;
    },

    onExportProgress(listener) {
      return listen(engineEvents.exportProgress, isExportProgress, listener);
    },

    onExportDone(listener) {
      return listen(engineEvents.exportDone, isExportResult, listener);
    },

    async provideProjectState(requestId, ui) {
      await provideProjectState(requestId, ui);
    },

    async setProjectDirty(dirty) {
      await setProjectDirty(dirty);
    },

    async projectCommand(command) {
      await projectCommand(command);
    },

    onProjectStateRequest(listener) {
      return listen(engineEvents.projectStateRequest, isProjectStateRequest, listener);
    },

    onProjectLoaded(listener) {
      // The engine sends no missingKit (or null) when the kit was found.
      return listen(engineEvents.projectLoaded, isProjectLoaded, (project) => {
        listener({ ...project, missingKit: project.missingKit ?? null });
      });
    },

    onProjectSaved(listener) {
      return listen(engineEvents.projectSaved, isProjectSaved, listener);
    },

    onProjectInfo(listener) {
      return listen(engineEvents.projectInfo, isProjectInfo, listener);
    },
  };
}
