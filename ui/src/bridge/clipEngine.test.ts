import { afterEach, describe, expect, it } from 'vitest';
import { addTempoChange, newClip, placeClip } from '../features/arranger/songModel';
import { useAppStore } from '../store/appStore';
import { FakeBridge } from '../test/fakeBridge';
import { songLimits, type LibraryGroove, type Pattern } from './messages';
import {
  addLibraryGrooveToSong,
  addPatternToSong,
  backToArranger,
  connectEngine,
  createClip,
  createClipAtPlayhead,
  createPattern,
  editPattern,
  flushPatternSync,
  openClipInEditor,
  renameClip,
  selectWorkTab,
  setClipFillFromLibrary,
  undoPattern,
} from './engine';

let disconnect: (() => void) | undefined;

afterEach(() => {
  disconnect?.();
  disconnect = undefined;
});

function pattern(name: string, bars = 4): Pattern {
  return {
    name,
    hits: [{ tick: 0, note: 36, velocity: 100 }],
    lengthInTicks: bars * 3840,
    timeSignature: { numerator: 4, denominator: 4 },
  };
}

const gallop: LibraryGroove = {
  id: 'own/metal/gallop',
  name: 'Gallop verse',
  style: 'Metal',
  part: 'Verse',
  bpm: 168,
  timeSignature: { numerator: 4, denominator: 4 },
  bars: 4,
  source: 'own',
};

function connect(): FakeBridge {
  const bridge = new FakeBridge();
  bridge.libraryPatterns = {
    [gallop.id]: pattern('Gallop verse'),
    fill: pattern('Tom run', 1),
  };
  disconnect = connectEngine(bridge);
  useAppStore.getState().grooveLibraryReceived({ grooves: [gallop], problems: [] });
  return bridge;
}

function clips() {
  return useAppStore
    .getState()
    .song.clips.map((clip) => [clip.groove.name, clip.startBar, clip.lengthBars]);
}

describe('addLibraryGrooveToSong', () => {
  it('copies the groove into a clip at the playhead and selects it', async () => {
    connect();
    useAppStore
      .getState()
      .transportStateReceived({ ...useAppStore.getState().transport, bpm: 168 });
    useAppStore.getState().songStartBarChanged(2);

    await addLibraryGrooveToSong(gallop.id);

    expect(clips()).toEqual([['Gallop verse', 2, 4]]);
    const clip = useAppStore.getState().song.clips[0];
    expect(clip?.origin).toEqual({ style: 'Metal', part: 'Verse' });
    expect(useAppStore.getState().songSelection).toEqual({ kind: 'clips', ids: [clip?.id] });
    // The first clip starts the song at the transport tempo.
    expect(useAppStore.getState().song.tempoChanges).toEqual([{ bar: 0, bpm: 168 }]);
  });

  it('goes to the end of the song when a clip is at the playhead, or to a given bar', async () => {
    connect();
    await addLibraryGrooveToSong(gallop.id);
    await addLibraryGrooveToSong(gallop.id);
    await addLibraryGrooveToSong(gallop.id, 20);
    expect(clips()).toEqual([
      ['Gallop verse', 0, 4],
      ['Gallop verse', 4, 4],
      ['Gallop verse', 20, 4],
    ]);
  });

  it('keeps the song tempo once the song has clips or tempo changes', async () => {
    connect();
    useAppStore.getState().songChanged(addTempoChange(useAppStore.getState().song, 8, 100));
    useAppStore
      .getState()
      .transportStateReceived({ ...useAppStore.getState().transport, bpm: 168 });
    await addLibraryGrooveToSong(gallop.id);
    expect(useAppStore.getState().song.tempoChanges[0]).toEqual({ bar: 0, bpm: 120 });
  });

  it('reports a groove that cannot be read', async () => {
    connect();
    await addLibraryGrooveToSong('missing');
    expect(useAppStore.getState().songSyncError).toBe('unknown groove missing');
    expect(clips()).toEqual([]);
  });
});

describe('a clip that does not fit into an empty song', () => {
  it('leaves the song as it is and reports the library groove', async () => {
    connect();
    useAppStore
      .getState()
      .transportStateReceived({ ...useAppStore.getState().transport, bpm: 168 });
    useAppStore.getState().songStartBarChanged(songLimits.maxBars - 2);
    const before = useAppStore.getState().song;

    await addLibraryGrooveToSong(gallop.id);

    expect(useAppStore.getState().song).toBe(before);
    expect(useAppStore.getState().songSyncError).toBe('The groove does not fit into the song.');
  });
});

describe('addPatternToSong', () => {
  function editorPattern() {
    const bridge = connect();
    createPattern(2);
    editPattern((current) => ({ ...current, name: 'Loose', hits: pattern('Loose').hits }));
    return bridge;
  }

  it('copies the pattern into a clip at the playhead and shows it in the arranger', async () => {
    const bridge = editorPattern();
    useAppStore
      .getState()
      .transportStateReceived({ ...useAppStore.getState().transport, bpm: 168 });
    useAppStore.getState().songStartBarChanged(3);

    await addPatternToSong();

    const state = useAppStore.getState();
    expect(clips()).toEqual([['Loose', 3, 2]]);
    expect(state.song.clips[0]?.groove).toEqual(state.pattern);
    expect(state.workTab).toBe('arranger');
    expect(state.songSelection).toEqual({ kind: 'clips', ids: [state.song.clips[0]?.id] });
    expect(state.openClipId).toBeNull();
    // The first clip starts the song at the transport tempo.
    expect(state.song.tempoChanges).toEqual([{ bar: 0, bpm: 168 }]);
    expect(bridge.patterns.at(-1)?.name).toBe('Loose');
  });

  it('goes to the end of the song when a clip is at the playhead', async () => {
    editorPattern();
    await addLibraryGrooveToSong(gallop.id);
    await addPatternToSong();
    expect(clips()).toEqual([
      ['Gallop verse', 0, 4],
      ['Loose', 4, 2],
    ]);
  });

  it('leaves the pattern, its undo history and the unsaved marker as they are', async () => {
    editorPattern();
    const before = useAppStore.getState();

    await addPatternToSong();

    const after = useAppStore.getState();
    expect(after.pattern).toBe(before.pattern);
    expect(after.patternEdited).toBe(true);
    expect(after.undoStack).toEqual(before.undoStack);
    expect(after.redoStack).toEqual(before.redoStack);
  });

  it('keeps the clip and the pattern independent of each other', async () => {
    editorPattern();
    await addPatternToSong();
    await selectWorkTab('editor');

    editPattern((current) => ({ ...current, name: 'Loose 2', hits: [] }));
    expect(useAppStore.getState().song.clips[0]?.groove.name).toBe('Loose');
    expect(useAppStore.getState().song.clips[0]?.groove.hits).toHaveLength(1);

    await openClipInEditor(useAppStore.getState().song.clips[0]?.id ?? '');
    editPattern((current) => ({ ...current, name: 'Clip edit' }));
    await backToArranger();
    expect(useAppStore.getState().pattern?.name).toBe('Loose 2');
    expect(clips()).toEqual([['Clip edit', 0, 2]]);
  });

  it('takes one undo step in the song', async () => {
    editorPattern();
    const before = useAppStore.getState().song;
    await addPatternToSong();
    useAppStore.getState().songUndo();
    expect(useAppStore.getState().song).toBe(before);
  });

  it('stays in the editor with an error when the pattern does not fit', async () => {
    editorPattern();
    useAppStore.getState().songStartBarChanged(songLimits.maxBars - 1);
    const before = useAppStore.getState().song;

    await addPatternToSong();

    expect(useAppStore.getState().song).toBe(before);
    expect(useAppStore.getState().workTab).toBe('editor');
    expect(useAppStore.getState().grooveActionError).toBe(
      'The pattern does not fit into the song.',
    );

    useAppStore.getState().songStartBarChanged(0);
    await addPatternToSong();
    expect(useAppStore.getState().grooveActionError).toBeNull();
  });

  it('does nothing without a pattern or while a clip is open', async () => {
    connect();
    await addPatternToSong();
    expect(clips()).toEqual([]);
    expect(useAppStore.getState().workTab).toBe('editor');

    await addLibraryGrooveToSong(gallop.id);
    await openClipInEditor(useAppStore.getState().song.clips[0]?.id ?? '');
    await addPatternToSong();
    expect(clips()).toEqual([['Gallop verse', 0, 4]]);
  });
});

describe('creating clips', () => {
  it('creates an empty clip in the time signature there and opens it in the editor', async () => {
    connect();
    await createClip(4, 2);

    expect(clips()).toEqual([['New groove', 4, 2]]);
    const state = useAppStore.getState();
    expect(state.openClipId).toBe(state.song.clips[0]?.id);
    expect(state.workTab).toBe('editor');
    expect(state.pattern).toEqual(state.song.clips[0]?.groove);
  });

  it('places "+ New groove" at the playhead, or at the song end if a clip is there', async () => {
    connect();
    useAppStore
      .getState()
      .songChanged(placeClip(useAppStore.getState().song, newClip(pattern('A'), 0)));
    await createClipAtPlayhead(4);
    expect(clips()).toEqual([
      ['A', 0, 4],
      ['New groove', 4, 4],
    ]);
  });
});

describe('fills from the library', () => {
  it('sets, refuses and removes a fill', async () => {
    connect();
    await addLibraryGrooveToSong(gallop.id);
    const id = useAppStore.getState().song.clips[0]?.id ?? '';

    await setClipFillFromLibrary(id, 'fill');
    expect(useAppStore.getState().song.clips[0]?.fill?.name).toBe('Tom run');

    await setClipFillFromLibrary(id, gallop.id); // as long as the clip
    expect(useAppStore.getState().songSyncError).toMatch(/shorter than its clip/);

    await setClipFillFromLibrary(id, null);
    expect(useAppStore.getState().song.clips[0]?.fill).toBeNull();
  });
});

describe('clips in the editor', () => {
  async function songWithClip() {
    const bridge = connect();
    createPattern(2); // the loose pattern
    editPattern((current) => ({ ...current, name: 'Loose' }));
    await flushPatternSync();
    await addLibraryGrooveToSong(gallop.id);
    return { bridge, id: useAppStore.getState().song.clips[0]?.id ?? '' };
  }

  it('edits only the open clip, in one song step per visit', async () => {
    const { id } = await songWithClip();
    await selectWorkTab('arranger');
    await openClipInEditor(id);
    const undoSteps = useAppStore.getState().songUndoStack.length;

    editPattern((current) => ({ ...current, hits: [] }));
    editPattern((current) => ({ ...current, name: 'Gallop edit' }));

    const clip = useAppStore.getState().song.clips[0];
    expect(clip?.groove.hits).toEqual([]);
    expect(clip?.groove.name).toBe('Gallop edit');
    expect(useAppStore.getState().songUndoStack).toHaveLength(undoSteps + 1);

    undoPattern();
    expect(useAppStore.getState().song.clips[0]?.groove.name).toBe('Gallop verse');
  });

  it('gives the loose pattern back on "Back to arranger"', async () => {
    const { bridge, id } = await songWithClip();
    await openClipInEditor(id);
    expect(useAppStore.getState().pattern?.name).toBe('Gallop verse');

    await backToArranger();
    await flushPatternSync();

    const state = useAppStore.getState();
    expect(state.workTab).toBe('arranger');
    expect(state.openClipId).toBeNull();
    expect(state.pattern?.name).toBe('Loose');
    expect(state.patternEdited).toBe(true);
    expect(bridge.patterns.at(-1)?.name).toBe('Loose');
  });

  it('closes a clip that an undo in the arranger took away', async () => {
    const { id } = await songWithClip();
    await openClipInEditor(id);
    await selectWorkTab('arranger');
    useAppStore.getState().songUndo(); // takes the clip away again
    await selectWorkTab('editor');
    expect(useAppStore.getState().openClipId).toBeNull();
    expect(useAppStore.getState().pattern?.name).toBe('Loose');
  });

  it('renames a clip in the song, and the open clip through the editor pattern', async () => {
    const { id } = await songWithClip();
    renameClip(id, 'Verse gallop');
    expect(useAppStore.getState().song.clips[0]?.groove.name).toBe('Verse gallop');

    await openClipInEditor(id);
    renameClip(id, '  Chorus gallop ');
    expect(useAppStore.getState().pattern?.name).toBe('Chorus gallop');
    expect(useAppStore.getState().song.clips[0]?.groove.name).toBe('Chorus gallop');

    renameClip(id, '   ');
    expect(useAppStore.getState().song.clips[0]?.groove.name).toBe('Chorus gallop');
  });

  it('lets a new pattern replace the open clip in the editor', async () => {
    const { id } = await songWithClip();
    await openClipInEditor(id);
    createPattern(1);
    expect(useAppStore.getState().openClipId).toBeNull();
    editPattern((current) => ({ ...current, hits: [] }));
    expect(useAppStore.getState().song.clips[0]?.groove.hits).toHaveLength(1);
  });
});
