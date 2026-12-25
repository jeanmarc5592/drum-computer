import { act, fireEvent, render, screen } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, describe, expect, it } from 'vitest';
import { App } from '../App';
import { addTempoChange, emptySong, newClip, placeClip } from '../features/arranger/songModel';
import { newPattern } from '../features/editor/gridModel';
import { defaultMixer, updateChannel } from '../features/mixer/mixerModel';
import { projectUiToJson } from '../features/project/projectModel';
import { useAppStore } from '../store/appStore';
import { noGroove } from '../store/grooveSlice';
import { noKit } from '../store/kitSlice';
import { FakeBridge } from '../test/fakeBridge';
import { connectEngine, editMixer, editSong, flushPatternSync, undoSong } from './engine';

let disconnect: (() => void) | undefined;

afterEach(() => {
  disconnect?.();
  disconnect = undefined;
});

const fourFour = { numerator: 4, denominator: 4 };

async function connect(): Promise<FakeBridge> {
  const bridge = new FakeBridge();
  disconnect = connectEngine(bridge);
  await expect.poll(() => bridge.mixers.length).toBe(1);
  return bridge;
}

describe('saving a project', () => {
  it('answers the request with the song and the loose pattern, and is saved once written', async () => {
    const bridge = await connect();
    editSong((song) => addTempoChange(song, 4, 150));
    await expect.poll(() => bridge.projectDirtyCalls.at(-1)).toBe(true);

    act(() => {
      bridge.emitProjectStateRequest({ requestId: 3 });
    });
    const provided = bridge.providedProjectStates[0];
    expect(provided?.requestId).toBe(3);
    expect(provided?.ui).toEqual(projectUiToJson(useAppStore.getState().song, null));

    act(() => {
      bridge.emitProjectSaved({ requestId: 3 });
    });
    expect(bridge.projectDirtyCalls.at(-1)).toBe(false);
  });

  it('keeps changes made after the request as unsaved', async () => {
    const bridge = await connect();
    act(() => {
      bridge.emitProjectStateRequest({ requestId: 1 });
    });
    editMixer((mixer) => updateChannel(mixer, 0, { mute: true }));
    act(() => {
      bridge.emitProjectSaved({ requestId: 1 });
    });
    expect(bridge.projectDirtyCalls.at(-1)).toBe(true);
  });

  it('counts undoing back to the saved state as saved', async () => {
    const bridge = await connect();
    editSong((song) => addTempoChange(song, 8, 100));
    await expect.poll(() => bridge.projectDirtyCalls.at(-1)).toBe(true);
    undoSong();
    expect(bridge.projectDirtyCalls.at(-1)).toBe(false);
  });

  it('does not count the groove loaded on start as a change', async () => {
    const bridge = await connect();
    act(() => {
      bridge.emitGrooveState({
        ...noGroove,
        status: 'ready',
        name: 'Last groove',
        bars: 1,
        lengthInTicks: 3840,
      });
    });
    expect(useAppStore.getState().pattern?.name).toBe('Last groove');
    expect(bridge.projectDirtyCalls.filter((dirty) => dirty)).toEqual([]);
  });
});

describe('opening a project', () => {
  it('puts the song, the pattern and the mixer in place and sends them', async () => {
    const bridge = await connect();
    const groove = { ...newPattern(1, fourFour), name: 'Verse' };
    const song = { ...placeClip(emptySong(120), newClip(groove, 0)), name: 'Highway' };
    const pattern = { ...newPattern(2, fourFour), name: 'Loose idea' };
    const mixer = updateChannel(defaultMixer(), 1, { gainDb: -6 });

    act(() => {
      bridge.emitProjectLoaded({
        ui: JSON.parse(JSON.stringify(projectUiToJson(song, pattern))) as Record<string, unknown>,
        mixer,
        missingKit: '/kits/gone.sfz',
      });
    });

    const state = useAppStore.getState();
    expect(state.song.name).toBe('Highway');
    expect(state.song.clips).toHaveLength(1);
    expect(state.songUndoStack).toEqual([]);
    expect(state.pattern).toEqual(pattern);
    expect(state.mixer).toEqual(mixer);
    expect(state.missingKit).toBe('/kits/gone.sfz');
    await flushPatternSync();
    expect(bridge.patterns.at(-1)).toEqual(pattern);
    await expect.poll(() => bridge.songs.at(-1)?.clips).toHaveLength(1);
    expect(bridge.projectDirtyCalls.filter((dirty) => dirty)).toEqual([]);
  });

  it('starts a new project empty', async () => {
    const bridge = await connect();
    editSong((song) => addTempoChange(song, 4, 150));
    act(() => {
      bridge.emitProjectLoaded({ ui: {}, mixer: defaultMixer(), missingKit: null });
    });
    expect(useAppStore.getState().song).toEqual(emptySong(120));
    expect(useAppStore.getState().pattern).toEqual(newPattern(2, fourFour));
    expect(bridge.projectDirtyCalls.at(-1)).toBe(false);
  });

  it('ends the missing-kit notice when a kit starts loading', async () => {
    const bridge = await connect();
    act(() => {
      bridge.emitProjectLoaded({ ui: {}, mixer: defaultMixer(), missingKit: '/kits/gone.sfz' });
      bridge.emitKitState({ ...noKit, status: 'loading', kitName: 'Other' });
    });
    expect(useAppStore.getState().missingKit).toBeNull();
  });
});

describe('pad names in a project', () => {
  it('saves the pad names and counts renaming as a change until it is undone', async () => {
    const bridge = await connect();
    act(() => {
      useAppStore.getState().padRenamed(36, 'Main kick');
    });
    expect(bridge.projectDirtyCalls.at(-1)).toBe(true);

    act(() => {
      bridge.emitProjectStateRequest({ requestId: 7 });
    });
    expect(bridge.providedProjectStates.at(-1)?.ui['padNames']).toEqual({ 36: 'Main kick' });

    act(() => {
      useAppStore.getState().padRenamed(36, null);
    });
    expect(bridge.projectDirtyCalls.at(-1)).toBe(false);
  });

  it('puts the pad names of an opened project in place and a new project clears them', async () => {
    const bridge = await connect();
    act(() => {
      bridge.emitProjectLoaded({
        ui: { padNames: { 42: 'Hats' } },
        mixer: defaultMixer(),
        missingKit: null,
      });
    });
    expect(useAppStore.getState().padNames).toEqual({ 42: 'Hats' });
    expect(bridge.projectDirtyCalls.filter((dirty) => dirty)).toEqual([]);

    act(() => {
      bridge.emitProjectLoaded({ ui: {}, mixer: defaultMixer(), missingKit: null });
    });
    expect(useAppStore.getState().padNames).toEqual({});
  });
});

describe('the project in the window', () => {
  it('shows the project name with a dot for unsaved changes', async () => {
    const bridge = await connect();
    render(<App />);
    act(() => {
      bridge.emitProjectInfo({ name: 'Highway', path: '/songs/Highway.drumproj', dirty: true });
    });
    expect(screen.getByText('Highway')).toBeInTheDocument();
    expect(screen.getByRole('img', { name: 'Unsaved changes' })).toBeInTheDocument();
  });

  it('offers Find kit… for a missing kit', async () => {
    const bridge = await connect();
    render(<App />);
    act(() => {
      bridge.emitProjectLoaded({ ui: {}, mixer: defaultMixer(), missingKit: '/kits/gone.sfz' });
    });
    expect(screen.getByRole('alert')).toHaveTextContent('/kits/gone.sfz');
    await userEvent.click(screen.getByRole('button', { name: 'Find kit…' }));
    expect(bridge.chooseKitCalls).toBe(1);
  });

  it('forwards the File menu shortcuts', async () => {
    const bridge = await connect();
    render(<App />);
    fireEvent.keyDown(window, { key: 's', metaKey: true });
    fireEvent.keyDown(window, { key: 'S', ctrlKey: true, shiftKey: true });
    fireEvent.keyDown(window, { key: 'n', ctrlKey: true });
    fireEvent.keyDown(window, { key: 'o', metaKey: true });
    fireEvent.keyDown(window, { key: 's' });
    expect(bridge.projectCommands).toEqual(['save', 'saveAs', 'new', 'open']);
  });
});
