import { describe, expect, it } from 'vitest';
import type { Pattern } from '../bridge/messages';
import { addTempoChange, emptySong, newClip, placeClip } from '../features/arranger/songModel';
import { useAppStore } from './appStore';
import { maxUndoSteps } from './patternSlice';
import { arrangerZoom } from './songSlice';

const groove: Pattern = {
  name: 'Groove',
  hits: [{ tick: 0, note: 36, velocity: 100 }],
  lengthInTicks: 3840,
  timeSignature: { numerator: 4, denominator: 4 },
};

describe('song slice', () => {
  it('starts with an empty song in the editor tab', () => {
    const state = useAppStore.getState();
    expect(state.song).toEqual(emptySong(120));
    expect(state.workTab).toBe('editor');
    expect(state.openClipId).toBeNull();
    expect(state.arrangerZoom).toBe(arrangerZoom.default);
    expect(state.followPlayhead).toBe(true);
    expect(state.songStartBar).toBe(0);
  });

  it('undoes and redoes song edits', () => {
    const first = useAppStore.getState().song;
    const second = addTempoChange(first, 4, 140);
    const third = addTempoChange(second, 8, 160);
    useAppStore.getState().songChanged(second);
    useAppStore.getState().songChanged(third);

    useAppStore.getState().songUndo();
    expect(useAppStore.getState().song).toBe(second);
    useAppStore.getState().songUndo();
    expect(useAppStore.getState().song).toBe(first);
    useAppStore.getState().songUndo();
    expect(useAppStore.getState().song).toBe(first);

    useAppStore.getState().songRedo();
    useAppStore.getState().songRedo();
    expect(useAppStore.getState().song).toBe(third);
  });

  it('keeps one undo step per group', () => {
    const first = useAppStore.getState().song;
    useAppStore.getState().songChanged(addTempoChange(first, 2, 100), { group: 'drag' });
    useAppStore.getState().songChanged(addTempoChange(first, 3, 100), { group: 'drag' });
    useAppStore.getState().songUndo();
    expect(useAppStore.getState().song).toBe(first);
  });

  it('keeps at most 100 undo steps', () => {
    let song = useAppStore.getState().song;
    for (let bar = 1; bar <= maxUndoSteps + 5; bar += 1) {
      song = addTempoChange(song, bar, 100 + bar);
      useAppStore.getState().songChanged(song);
    }
    expect(useAppStore.getState().songUndoStack).toHaveLength(maxUndoSteps);
  });

  it('drops selected clips that an undo takes away', () => {
    const clip = newClip(groove, 0);
    useAppStore.getState().songChanged(placeClip(useAppStore.getState().song, clip));
    useAppStore.getState().songSelectionChanged({ kind: 'clips', ids: [clip.id] });
    expect(useAppStore.getState().songSelection).toEqual({ kind: 'clips', ids: [clip.id] });

    useAppStore.getState().songUndo();
    expect(useAppStore.getState().songSelection).toBeNull();
  });

  it('refuses to select what the song does not have', () => {
    useAppStore.getState().songSelectionChanged({ kind: 'section', id: 'missing' });
    expect(useAppStore.getState().songSelection).toBeNull();
    useAppStore.getState().songSelectionChanged({ kind: 'tempo', bar: 0 });
    expect(useAppStore.getState().songSelection).toEqual({ kind: 'tempo', bar: 0 });
  });

  it('keeps the zoom within 8 to 64 pixels per bar', () => {
    useAppStore.getState().arrangerZoomChanged(200);
    expect(useAppStore.getState().arrangerZoom).toBe(arrangerZoom.max);
    useAppStore.getState().arrangerZoomChanged(1);
    expect(useAppStore.getState().arrangerZoom).toBe(arrangerZoom.min);
  });
});
