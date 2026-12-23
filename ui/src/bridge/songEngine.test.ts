import { afterEach, describe, expect, it } from 'vitest';
import { addTempoChange, emptySong, toEngineSong } from '../features/arranger/songModel';
import { useAppStore } from '../store/appStore';
import { FakeBridge } from '../test/fakeBridge';
import {
  connectEngine,
  editSong,
  flushSongSync,
  redoSong,
  selectWorkTab,
  setSongStart,
  undoSong,
} from './engine';

let disconnect: (() => void) | undefined;

afterEach(() => {
  disconnect?.();
  disconnect = undefined;
});

function connect(): FakeBridge {
  const bridge = new FakeBridge();
  disconnect = connectEngine(bridge);
  return bridge;
}

describe('the song after the handshake', () => {
  it('sends the song, its start bar and the play source', async () => {
    const bridge = connect();
    await expect.poll(() => bridge.playSources).toEqual(['pattern']);
    expect(bridge.songs).toEqual([toEngineSong(emptySong(120))]);
    expect(bridge.songPositions).toEqual([0]);
  });

  it('reports a song the engine refuses', async () => {
    const bridge = new FakeBridge();
    bridge.songActionResult = { ok: false, error: 'setSong: too long' };
    disconnect = connectEngine(bridge);
    await expect.poll(() => useAppStore.getState().songSyncError).toBe('setSong: too long');
  });
});

describe('editSong', () => {
  it('stores the edit and sends the song once', async () => {
    const bridge = connect();
    await expect.poll(() => bridge.songs.length).toBe(1);
    editSong((song) => addTempoChange(song, 4, 140));
    editSong((song) => addTempoChange(song, 8, 150));
    await flushSongSync();
    expect(bridge.songs).toHaveLength(2);
    expect(bridge.songs[1]?.tempoChanges.map((change) => change.bar)).toEqual([0, 4, 8]);
  });

  it('ignores edits that change nothing', async () => {
    const bridge = connect();
    await expect.poll(() => bridge.songs.length).toBe(1);
    editSong((song) => song);
    await flushSongSync();
    expect(bridge.songs).toHaveLength(1);
    expect(useAppStore.getState().songUndoStack).toHaveLength(0);
  });

  it('undoes and redoes and sends each result', async () => {
    const bridge = connect();
    await expect.poll(() => bridge.songs.length).toBe(1);
    editSong((song) => addTempoChange(song, 4, 140));
    await flushSongSync();
    undoSong();
    await flushSongSync();
    expect(bridge.songs.at(-1)?.tempoChanges).toEqual([{ bar: 0, bpm: 120 }]);
    redoSong();
    await flushSongSync();
    expect(bridge.songs.at(-1)?.tempoChanges).toHaveLength(2);
  });

  it('records a song the engine refuses', async () => {
    const bridge = connect();
    await expect.poll(() => bridge.songs.length).toBe(1);
    bridge.songActionResult = { ok: false, error: 'setSong: the song is longer than 1000 bars' };
    editSong((song) => addTempoChange(song, 4, 140));
    await flushSongSync();
    expect(useAppStore.getState().songSyncError).toBe('setSong: the song is longer than 1000 bars');
  });
});

describe('selectWorkTab', () => {
  it('switches the play source with the tab', async () => {
    const bridge = connect();
    await expect.poll(() => bridge.playSources.length).toBe(1);
    await selectWorkTab('arranger');
    expect(useAppStore.getState().workTab).toBe('arranger');
    await selectWorkTab('arranger');
    await selectWorkTab('editor');
    expect(bridge.playSources).toEqual(['pattern', 'song', 'pattern']);
  });
});

describe('setSongStart', () => {
  it('moves the start bar within the song limit', async () => {
    const bridge = connect();
    await expect.poll(() => bridge.songPositions.length).toBe(1);
    await setSongStart(12);
    await setSongStart(5000);
    await setSongStart(-3);
    expect(bridge.songPositions).toEqual([0, 12, 999, 0]);
    expect(useAppStore.getState().songStartBar).toBe(0);
  });
});
