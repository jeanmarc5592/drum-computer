import { afterEach, describe, expect, it } from 'vitest';
import { useAppStore } from '../store/appStore';
import { defaultTransport } from '../store/transportSlice';
import type { GrooveState, KitState } from './messages';
import { FakeBridge } from '../test/fakeBridge';
import {
  chooseGroove,
  chooseKit,
  choosePadSample,
  clearPadSample,
  connectEngine,
  createPattern,
  editPattern,
  flushPatternSync,
  importGrooves,
  loadLibraryGroove,
  openAudioSettings,
  pingEngine,
  redoPattern,
  removeGroove,
  renameGroove,
  saveGroove,
  stopPreview,
  togglePreview,
  togglePlayback,
  triggerPad,
  undoPattern,
  updateTransport,
} from './engine';

const info = { appVersion: '0.0.1', juceVersion: 'JUCE v9.0.7' };

let disconnect: (() => void) | undefined;

afterEach(() => {
  disconnect?.();
  disconnect = undefined;
});

describe('connectEngine', () => {
  it('tells the engine the UI is ready', () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    expect(bridge.uiReadyCalls).toBe(1);
  });

  it('stores engine info sent by the engine', () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    bridge.emitEngineInfo(info);
    expect(useAppStore.getState().engineStatus).toBe('connected');
    expect(useAppStore.getState().engineInfo).toEqual(info);
  });

  it('marks the engine unavailable when the handshake fails', async () => {
    const bridge = new FakeBridge();
    bridge.uiReadyError = new Error('no backend');
    disconnect = connectEngine(bridge);
    await expect.poll(() => useAppStore.getState().engineStatus).toBe('unavailable');
  });

  it('stops listening after disconnecting', () => {
    const bridge = new FakeBridge();
    connectEngine(bridge)();
    expect(bridge.listenerCount).toBe(0);
  });
});

describe('pingEngine', () => {
  it('stores the reply of the engine', async () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    await pingEngine('hello');
    expect(bridge.pingMessages).toEqual(['hello']);
    expect(useAppStore.getState().ping).toEqual({ state: 'replied', reply: 'pong' });
  });

  it('stores an error reply', async () => {
    const bridge = new FakeBridge();
    bridge.pingResult = { ok: false, error: 'too long' };
    disconnect = connectEngine(bridge);
    await pingEngine('hello');
    expect(useAppStore.getState().ping).toEqual({ state: 'failed', error: 'too long' });
  });

  it('stores a failure when the call is rejected', async () => {
    const bridge = new FakeBridge();
    bridge.pingResult = new Error('connection lost');
    disconnect = connectEngine(bridge);
    await pingEngine('hello');
    expect(useAppStore.getState().ping).toEqual({ state: 'failed', error: 'connection lost' });
  });

  it('fails without a connected engine', async () => {
    await pingEngine('hello');
    expect(useAppStore.getState().ping).toEqual({
      state: 'failed',
      error: 'Engine not connected',
    });
  });
});

const kitReady: KitState = {
  status: 'ready',
  kitName: 'Rock Kit',
  progress: 1,
  availableNotes: [36],
  warnings: [],
  error: '',
  padSamples: [],
};

describe('kit state', () => {
  it('stores kit states sent by the engine', () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    bridge.emitKitState(kitReady);
    expect(useAppStore.getState().kit.kitName).toBe('Rock Kit');
  });

  it('stops listening for kit states after disconnecting', () => {
    const bridge = new FakeBridge();
    connectEngine(bridge)();
    expect(bridge.kitStateListenerCount).toBe(0);
  });
});

describe('chooseKit', () => {
  it('asks the engine to open the kit dialog', async () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    await chooseKit();
    expect(bridge.chooseKitCalls).toBe(1);
    expect(useAppStore.getState().kitActionError).toBeNull();
  });

  it('stores an error reply', async () => {
    const bridge = new FakeBridge();
    bridge.chooseKitResult = { ok: false, error: 'a file dialog is already open' };
    disconnect = connectEngine(bridge);
    await chooseKit();
    expect(useAppStore.getState().kitActionError).toBe('a file dialog is already open');
  });

  it('stores a rejected call', async () => {
    const bridge = new FakeBridge();
    bridge.chooseKitResult = new Error('connection lost');
    disconnect = connectEngine(bridge);
    await chooseKit();
    expect(useAppStore.getState().kitActionError).toBe('connection lost');
  });

  it('fails without a connected engine', async () => {
    await chooseKit();
    expect(useAppStore.getState().kitActionError).toBe('Engine not connected');
  });
});

describe('pad samples', () => {
  it('asks the engine for a sample on the pad of a note', async () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    await choosePadSample(36);
    expect(bridge.choosePadSampleCalls).toEqual([36]);
    expect(useAppStore.getState().kitActionError).toBeNull();
  });

  it('asks the engine to take the sample off a pad', async () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    await clearPadSample(42);
    expect(bridge.clearPadSampleCalls).toEqual([42]);
    expect(useAppStore.getState().kitActionError).toBeNull();
  });

  it('stores error replies and rejected calls', async () => {
    const bridge = new FakeBridge();
    bridge.choosePadSampleResult = { ok: false, error: 'a file dialog is already open' };
    bridge.clearPadSampleResult = new Error('connection lost');
    disconnect = connectEngine(bridge);
    await choosePadSample(36);
    expect(useAppStore.getState().kitActionError).toBe('a file dialog is already open');
    await clearPadSample(36);
    expect(useAppStore.getState().kitActionError).toBe('connection lost');
  });

  it('keeps the pad samples of the kit state', () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    const padSample = {
      note: 36,
      name: 'kick',
      status: 'ready' as const,
      path: '/samples/kick.wav',
      error: '',
    };
    bridge.emitKitState({ ...kitReady, padSamples: [padSample] });
    expect(useAppStore.getState().kit.padSamples).toEqual([padSample]);
  });
});

describe('triggerPad', () => {
  it('sends the note and velocity to the engine', async () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    await triggerPad(38, 90);
    expect(bridge.padHits).toEqual([{ note: 38, velocity: 90 }]);
  });

  it('stores an error reply', async () => {
    const bridge = new FakeBridge();
    bridge.triggerPadResult = { ok: false, error: 'too many pad hits at once' };
    disconnect = connectEngine(bridge);
    await triggerPad(38, 90);
    expect(useAppStore.getState().kitActionError).toBe('too many pad hits at once');
  });

  it('clears an earlier error after a successful hit', async () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    useAppStore.getState().kitActionFailed('old error');
    await triggerPad(38, 90);
    expect(useAppStore.getState().kitActionError).toBeNull();
  });
});

describe('openAudioSettings', () => {
  it('asks the engine to open the audio settings', async () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    await openAudioSettings();
    expect(bridge.openAudioSettingsCalls).toBe(1);
  });

  it('stores a rejected call', async () => {
    const bridge = new FakeBridge();
    bridge.openAudioSettingsError = new Error('connection lost');
    disconnect = connectEngine(bridge);
    await openAudioSettings();
    expect(useAppStore.getState().transportActionError).toBe('connection lost');
    expect(useAppStore.getState().kitActionError).toBeNull();
  });
});

const grooveReady: GrooveState = {
  status: 'ready',
  name: 'Rock 1',
  bars: 2,
  notes: [36, 38],
  warnings: [],
  error: '',
  hits: [],
  lengthInTicks: 7680,
  timeSignature: { numerator: 4, denominator: 4 },
  edited: false,
};

describe('groove and transport events', () => {
  it('stores groove states, transport states and playheads sent by the engine', () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    bridge.emitGrooveState(grooveReady);
    bridge.emitTransportState({ ...defaultTransport, bpm: 96 });
    bridge.emitPlayhead({ playing: true, countingIn: false, bar: 1, beat: 2, tick: 0 });

    expect(useAppStore.getState().groove).toEqual(grooveReady);
    expect(useAppStore.getState().transport.bpm).toBe(96);
    expect(useAppStore.getState().playhead.bar).toBe(1);
  });

  it('stops listening to every event after disconnecting', () => {
    const bridge = new FakeBridge();
    connectEngine(bridge)();
    expect(bridge.eventListenerCount).toBe(0);
  });
});

describe('chooseGroove', () => {
  it('asks the engine to open the groove dialog', async () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    await chooseGroove();
    expect(bridge.chooseGrooveCalls).toBe(1);
    expect(useAppStore.getState().grooveActionError).toBeNull();
  });

  it('stores an error reply', async () => {
    const bridge = new FakeBridge();
    bridge.chooseGrooveResult = { ok: false, error: 'a file dialog is already open' };
    disconnect = connectEngine(bridge);
    await chooseGroove();
    expect(useAppStore.getState().grooveActionError).toBe('a file dialog is already open');
  });

  it('fails without a connected engine', async () => {
    await chooseGroove();
    expect(useAppStore.getState().grooveActionError).toBe('Engine not connected');
  });
});

describe('updateTransport', () => {
  it('sends the changed settings to the engine', async () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    await updateTransport({ bpm: 140, loop: false });
    expect(bridge.transportUpdates).toEqual([{ bpm: 140, loop: false }]);
    expect(useAppStore.getState().transportActionError).toBeNull();
  });

  it('stores an error reply', async () => {
    const bridge = new FakeBridge();
    bridge.updateTransportResult = { ok: false, error: "invalid or unknown field 'bpm'" };
    disconnect = connectEngine(bridge);
    await updateTransport({ bpm: 400 });
    expect(useAppStore.getState().transportActionError).toBe("invalid or unknown field 'bpm'");
  });

  it('stores a rejected call', async () => {
    const bridge = new FakeBridge();
    bridge.updateTransportResult = new Error('connection lost');
    disconnect = connectEngine(bridge);
    await updateTransport({ playing: true });
    expect(useAppStore.getState().transportActionError).toBe('connection lost');
  });
});

describe('togglePlayback', () => {
  it('starts playback while stopped', async () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    await togglePlayback();
    expect(bridge.transportUpdates).toEqual([{ playing: true }]);
  });

  it('stops playback while playing', async () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    bridge.emitTransportState({ ...defaultTransport, playing: true });
    await togglePlayback();
    expect(bridge.transportUpdates).toEqual([{ playing: false }]);
  });
});

const twoBars = {
  name: 'Test',
  hits: [{ tick: 0, note: 36, velocity: 100 }],
  lengthInTicks: 7680,
  timeSignature: { numerator: 4, denominator: 4 },
};

describe('editPattern', () => {
  it('changes the pattern and sends it to the engine once per frame', async () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    useAppStore.getState().patternLoaded(twoBars, false);

    editPattern((pattern) => ({ ...pattern, hits: [] }));
    editPattern((pattern) => ({ ...pattern, lengthInTicks: 3840 }));
    expect(useAppStore.getState().pattern?.lengthInTicks).toBe(3840);

    await flushPatternSync();
    expect(bridge.patterns).toEqual([{ ...twoBars, hits: [], lengthInTicks: 3840 }]);
  });

  it('sends nothing when the edit changes nothing', async () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    useAppStore.getState().patternLoaded(twoBars, false);

    editPattern((pattern) => pattern);
    await flushPatternSync();
    expect(bridge.patterns).toEqual([]);
    expect(useAppStore.getState().patternEdited).toBe(false);
  });

  it('stores an error reply from the engine', async () => {
    const bridge = new FakeBridge();
    bridge.setPatternResult = { ok: false, error: 'setPattern: invalid time signature' };
    disconnect = connectEngine(bridge);
    useAppStore.getState().patternLoaded(twoBars, false);

    editPattern((pattern) => ({ ...pattern, hits: [] }));
    await flushPatternSync();
    expect(useAppStore.getState().patternSyncError).toBe('setPattern: invalid time signature');
  });
});

describe('undo and redo', () => {
  it('sends the restored pattern to the engine', async () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    useAppStore.getState().patternLoaded(twoBars, false);
    editPattern((pattern) => ({ ...pattern, hits: [] }));
    await flushPatternSync();

    undoPattern();
    await flushPatternSync();
    expect(bridge.patterns.at(-1)).toEqual(twoBars);

    redoPattern();
    await flushPatternSync();
    expect(bridge.patterns.at(-1)?.hits).toEqual([]);
  });
});

describe('createPattern', () => {
  it('starts an empty, unsaved pattern in the current time signature', async () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    bridge.emitTransportState({
      ...defaultTransport,
      timeSignature: { numerator: 3, denominator: 4 },
    });

    createPattern(4);
    await flushPatternSync();

    expect(useAppStore.getState().pattern).toEqual({
      name: 'Untitled',
      hits: [],
      lengthInTicks: 4 * 2880,
      timeSignature: { numerator: 3, denominator: 4 },
    });
    expect(useAppStore.getState().patternEdited).toBe(true);
    expect(bridge.patterns).toHaveLength(1);
  });
});

describe('saveGroove', () => {
  it('sends pending edits before opening the save dialog', async () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    useAppStore.getState().patternLoaded(twoBars, false);
    editPattern((pattern) => ({ ...pattern, hits: [] }));

    await saveGroove();
    expect(bridge.patterns).toHaveLength(1);
    expect(bridge.saveGrooveCalls).toBe(1);
  });

  it('stores an error reply', async () => {
    const bridge = new FakeBridge();
    bridge.saveGrooveResult = { ok: false, error: 'could not write' };
    disconnect = connectEngine(bridge);
    await saveGroove();
    expect(useAppStore.getState().grooveActionError).toBe('could not write');
  });
});

describe('groove library', () => {
  const library = {
    grooves: [
      {
        id: 'blast',
        name: 'Blast',
        style: 'Metal',
        part: 'Chorus',
        bpm: 200,
        timeSignature: { numerator: 4, denominator: 4 },
        bars: 2,
        source: 'own' as const,
      },
    ],
    problems: [],
  };

  it('stores the library and the preview sent by the engine', () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    bridge.emitGrooveLibrary(library);
    bridge.emitLibraryPreview({ id: 'blast' });
    expect(useAppStore.getState().libraryGrooves).toEqual(library.grooves);
    expect(useAppStore.getState().previewId).toBe('blast');
  });

  it('previews a groove after sending pending edits', async () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    useAppStore.getState().patternLoaded(twoBars, false);
    editPattern((pattern) => ({ ...pattern, hits: [] }));

    await togglePreview('blast');
    expect(bridge.patterns).toHaveLength(1);
    expect(bridge.previewedIds).toEqual(['blast']);
  });

  it('stops the preview when the previewed groove is toggled again', async () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    bridge.emitLibraryPreview({ id: 'blast' });

    await togglePreview('blast');
    expect(bridge.previewedIds).toEqual([]);
    expect(bridge.stopPreviewCalls).toBe(1);

    await stopPreview();
    expect(bridge.stopPreviewCalls).toBe(2);
  });

  it('uses, renames and removes grooves', async () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    await loadLibraryGroove('blast');
    await renameGroove('user-mine', 'Better');
    await removeGroove('user-mine');
    expect(bridge.usedIds).toEqual(['blast']);
    expect(bridge.renames).toEqual([{ id: 'user-mine', name: 'Better' }]);
    expect(bridge.removedIds).toEqual(['user-mine']);
  });

  it('records the outcome of an import', async () => {
    const bridge = new FakeBridge();
    bridge.importGroovesResult = {
      ok: true,
      cancelled: false,
      imported: 2,
      errors: ['x.mid: bad'],
    };
    disconnect = connectEngine(bridge);

    await importGrooves({ style: 'Metal', part: 'Fill' });
    expect(bridge.importRequests).toEqual([{ style: 'Metal', part: 'Fill' }]);
    expect(useAppStore.getState().libraryNotice).toBe('Imported 2 grooves');
    expect(useAppStore.getState().importErrors).toEqual(['x.mid: bad']);
  });

  it('records nothing when the import dialog is cancelled', async () => {
    const bridge = new FakeBridge();
    bridge.importGroovesResult = { ok: true, cancelled: true, imported: 0, errors: [] };
    disconnect = connectEngine(bridge);

    await importGrooves({ style: 'Metal', part: 'Fill' });
    expect(useAppStore.getState().libraryNotice).toBeNull();
  });

  it('stores an error reply', async () => {
    const bridge = new FakeBridge();
    bridge.libraryActionResult = { ok: false, error: 'unknown groove' };
    disconnect = connectEngine(bridge);
    await loadLibraryGroove('nope');
    expect(useAppStore.getState().libraryActionError).toBe('unknown groove');
  });
});
