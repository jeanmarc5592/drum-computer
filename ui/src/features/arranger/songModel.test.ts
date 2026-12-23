import { describe, expect, it } from 'vitest';
import type { Pattern, TimeSignature } from '../../bridge/messages';
import {
  addSection,
  addTempoChange,
  barAtTick,
  clipAt,
  duplicateClips,
  duplicateSection,
  emptySong,
  meterChanges,
  moveClip,
  moveClips,
  moveSection,
  moveTempoChange,
  newClip,
  placeClip,
  removeClips,
  removeSection,
  removeTempoChange,
  renameClip,
  renameSection,
  resizeClip,
  sectionAt,
  setClipCrash,
  setClipFill,
  setLoopRange,
  setTempo,
  songDurationSeconds,
  songLengthBars,
  tempoAt,
  tickAtBar,
  timeSignatureAt,
  toEngineSong,
  updateClipGroove,
  type Clip,
  type Song,
} from './songModel';

const fourFour: TimeSignature = { numerator: 4, denominator: 4 };
const sevenEight: TimeSignature = { numerator: 7, denominator: 8 };

function groove(bars = 1, timeSignature = fourFour, name = 'Groove'): Pattern {
  const barTicks = (timeSignature.numerator * 3840) / timeSignature.denominator;
  return {
    name,
    hits: [{ tick: 0, note: 36, velocity: 100 }],
    lengthInTicks: bars * barTicks,
    timeSignature,
  };
}

function songWith(...clips: [number, number, Pattern?][]): Song {
  return clips.reduce(
    (song, [startBar, lengthBars, pattern]) =>
      placeClip(song, { ...newClip(pattern ?? groove(), startBar), lengthBars }),
    emptySong(120),
  );
}

function layout(song: Song): [number, number][] {
  return song.clips.map((clip) => [clip.startBar, clip.lengthBars]);
}

describe('emptySong', () => {
  it('starts untitled, empty and at the given tempo from bar 1', () => {
    const song = emptySong(132);
    expect(song.name).toBe('Untitled song');
    expect(song.clips).toEqual([]);
    expect(song.sections).toEqual([]);
    expect(song.tempoChanges).toEqual([{ bar: 0, bpm: 132 }]);
    expect(song.loopRange).toBeNull();
    expect(songLengthBars(song)).toBe(0);
  });
});

describe('newClip', () => {
  it('copies the groove and takes its length', () => {
    const pattern = groove(4);
    const clip = newClip(pattern, 3, { style: 'Metal', part: 'Verse' });
    expect(clip.startBar).toBe(3);
    expect(clip.lengthBars).toBe(4);
    expect(clip.groove).toEqual(pattern);
    expect(clip.groove).not.toBe(pattern);
    expect(clip.fill).toBeNull();
    expect(clip.crashOnDownbeat).toBe(false);
    expect(clip.origin).toEqual({ style: 'Metal', part: 'Verse' });
    expect(newClip(pattern, 0).id).not.toBe(clip.id);
  });
});

describe('placeClip', () => {
  it('keeps clips sorted and allows gaps', () => {
    const song = songWith([8, 4], [0, 4]);
    expect(layout(song)).toEqual([
      [0, 4],
      [8, 4],
    ]);
    expect(songLengthBars(song)).toBe(12);
  });

  it('shortens a clip whose end it covers', () => {
    expect(layout(songWith([0, 8], [6, 4]))).toEqual([
      [0, 6],
      [6, 4],
    ]);
  });

  it('shortens a clip whose start it covers', () => {
    expect(layout(songWith([4, 8], [2, 4]))).toEqual([
      [2, 4],
      [6, 6],
    ]);
  });

  it('replaces a clip it covers completely', () => {
    expect(layout(songWith([2, 2], [0, 8]))).toEqual([[0, 8]]);
  });

  it('cuts a longer clip in two when placed inside it', () => {
    expect(layout(songWith([0, 12], [4, 2]))).toEqual([
      [0, 4],
      [4, 2],
      [6, 6],
    ]);
  });

  it('drops a fill that no longer fits a shortened clip', () => {
    let song = songWith([0, 4]);
    const id = song.clips[0]?.id ?? '';
    song = setClipFill(song, id, groove(2));
    song = placeClip(song, newClip(groove(), 2));
    expect(song.clips[0]?.lengthBars).toBe(2);
    expect(song.clips[0]?.fill).toBeNull();
  });

  it('refuses a clip past the song limit', () => {
    const song = songWith([0, 4]);
    expect(placeClip(song, { ...newClip(groove(), 999), lengthBars: 2 })).toBe(song);
  });
});

describe('moveClip and resizeClip', () => {
  it('moves a clip and covers what is at the target', () => {
    const song = songWith([0, 4], [8, 4]);
    const moved = moveClip(song, song.clips[0]?.id ?? '', 10);
    expect(layout(moved)).toEqual([
      [8, 2],
      [10, 4],
    ]);
  });

  it('does not move a clip before bar 1', () => {
    const song = songWith([2, 4]);
    expect(layout(moveClip(song, song.clips[0]?.id ?? '', -3))).toEqual([[0, 4]]);
  });

  it('resizes within 1 to 256 bars and covers the clips after it', () => {
    const song = songWith([0, 4], [4, 4]);
    const id = song.clips[0]?.id ?? '';
    expect(layout(resizeClip(song, id, 6))).toEqual([
      [0, 6],
      [6, 2],
    ]);
    expect(layout(resizeClip(song, id, 0))).toEqual([
      [0, 1],
      [4, 4],
    ]);
    expect(resizeClip(song, id, 300).clips[0]?.lengthBars).toBe(256);
  });
});

describe('duplicateClips and removeClips', () => {
  it('puts a copy directly after the original', () => {
    const song = songWith([0, 4], [4, 4]);
    const { song: next, ids } = duplicateClips(song, [song.clips[0]?.id ?? '']);
    expect(layout(next)).toEqual([
      [0, 4],
      [4, 4],
    ]);
    expect(ids).toHaveLength(1);
    expect(next.clips[1]?.id).toBe(ids[0]);
  });

  it('copies several clips as one block', () => {
    const song = songWith([0, 2], [3, 1]);
    const { song: next } = duplicateClips(
      song,
      song.clips.map((clip) => clip.id),
    );
    expect(layout(next)).toEqual([
      [0, 2],
      [3, 1],
      [4, 2],
      [7, 1],
    ]);
  });

  it('removes clips and leaves a gap', () => {
    const song = songWith([0, 4], [4, 4], [8, 4]);
    expect(layout(removeClips(song, [song.clips[1]?.id ?? '']))).toEqual([
      [0, 4],
      [8, 4],
    ]);
  });
});

describe('clip settings', () => {
  it('sets a fill only if it is shorter than the clip and in its time signature', () => {
    const song = songWith([0, 4]);
    const id = song.clips[0]?.id ?? '';
    expect(setClipFill(song, id, groove(1)).clips[0]?.fill).toEqual(groove(1));
    expect(setClipFill(song, id, groove(4))).toBe(song);
    expect(setClipFill(song, id, groove(1, sevenEight))).toBe(song);
    expect(setClipFill(setClipFill(song, id, groove(1)), id, null).clips[0]?.fill).toBeNull();
  });

  it('renames a clip, trimmed and at most 100 characters; an empty name is refused', () => {
    const song = songWith([0, 4], [4, 4]);
    const id = song.clips[0]?.id ?? '';
    const renamed = renameClip(song, id, '  Gallop verse  ');
    expect(renamed.clips[0]?.groove.name).toBe('Gallop verse');
    expect(renamed.clips[1]?.groove.name).toBe('Groove');
    expect(renameClip(song, id, '   ')).toBe(song);
    expect(renameClip(renamed, id, 'Gallop verse')).toBe(renamed);
    expect(renameClip(song, id, 'x'.repeat(150)).clips[0]?.groove.name).toHaveLength(100);
  });

  it('switches the crash on the downbeat', () => {
    const song = songWith([0, 4]);
    const id = song.clips[0]?.id ?? '';
    expect(setClipCrash(song, id, true).clips[0]?.crashOnDownbeat).toBe(true);
  });

  it('changes only the edited clip', () => {
    const shared = groove(1, fourFour, 'Gallop');
    const song = songWith([0, 1, shared], [1, 1, shared]);
    const edited = { ...shared, hits: [] };
    const next = updateClipGroove(song, song.clips[0]?.id ?? '', edited);
    expect(next.clips[0]?.groove.hits).toEqual([]);
    expect(next.clips[1]?.groove.hits).toHaveLength(1);
  });

  it('grows the clip when its groove gets longer', () => {
    const song = songWith([0, 1]);
    const next = updateClipGroove(song, song.clips[0]?.id ?? '', groove(2));
    expect(next.clips[0]?.lengthBars).toBe(2);
  });
});

describe('sections', () => {
  it('numbers sections of the same type', () => {
    let song = addSection(emptySong(120), 'verse', 0, 8);
    song = addSection(song, 'chorus', 8, 8);
    song = addSection(song, 'verse', 16, 8);
    expect(song.sections.map((section) => section.name)).toEqual([
      'Verse 1',
      'Chorus 1',
      'Verse 2',
    ]);
  });

  it('shortens the sections a new one covers', () => {
    let song = addSection(emptySong(120), 'verse', 0, 8);
    song = addSection(song, 'chorus', 6, 4);
    expect(song.sections.map((section) => [section.startBar, section.lengthBars])).toEqual([
      [0, 6],
      [6, 4],
    ]);
  });

  it('renames a section', () => {
    const song = addSection(emptySong(120), 'bridge', 0, 4);
    const id = song.sections[0]?.id ?? '';
    expect(renameSection(song, id, 'Middle 8').sections[0]?.name).toBe('Middle 8');
  });

  it('moves a section with its clips and tempo changes', () => {
    let song = songWith([0, 4], [4, 4]);
    song = addSection(song, 'verse', 4, 4);
    song = addTempoChange(song, 6, 140);
    const id = song.sections[0]?.id ?? '';

    const moved = moveSection(song, id, 12);

    expect(moved.sections[0]?.startBar).toBe(12);
    expect(layout(moved)).toEqual([
      [0, 4],
      [12, 4],
    ]);
    // The bars around both places keep their tempo.
    expect(moved.tempoChanges).toEqual([
      { bar: 0, bpm: 120 },
      { bar: 8, bpm: 140 },
      { bar: 12, bpm: 120 },
      { bar: 14, bpm: 140 },
    ]);
  });

  it('duplicates a section after itself and pushes the rest right', () => {
    let song = songWith([0, 4], [4, 4], [8, 4]);
    song = addSection(song, 'chorus', 4, 4);
    song = addTempoChange(song, 4, 150);
    song = addTempoChange(song, 8, 100);
    const id = song.sections[0]?.id ?? '';

    const { song: next, id: copyId } = duplicateSection(song, id);

    expect(layout(next)).toEqual([
      [0, 4],
      [4, 4],
      [8, 4],
      [12, 4],
    ]);
    expect(next.sections.map((section) => [section.name, section.startBar])).toEqual([
      ['Chorus 1', 4],
      ['Chorus 2', 8],
    ]);
    expect(next.sections[1]?.id).toBe(copyId);
    expect(next.tempoChanges).toEqual([
      { bar: 0, bpm: 120 },
      { bar: 4, bpm: 150 },
      { bar: 12, bpm: 100 },
    ]);
  });

  it('removes a section with its clips and closes the gap', () => {
    let song = songWith([0, 4], [4, 4], [8, 4]);
    song = addSection(song, 'bridge', 4, 4);
    song = addTempoChange(song, 4, 90);
    const id = song.sections[0]?.id ?? '';

    const next = removeSection(song, id);

    expect(layout(next)).toEqual([
      [0, 4],
      [4, 4],
    ]);
    expect(next.sections).toEqual([]);
    // The tempo in force after the section goes on where it was.
    expect(next.tempoChanges).toEqual([
      { bar: 0, bpm: 120 },
      { bar: 4, bpm: 90 },
    ]);
  });

  it('finds the section at a bar', () => {
    const song = addSection(emptySong(120), 'intro', 2, 4);
    expect(sectionAt(song, 1)).toBeUndefined();
    expect(sectionAt(song, 5)?.name).toBe('Intro 1');
    expect(sectionAt(song, 6)).toBeUndefined();
  });
});

describe('tempo changes', () => {
  it('adds, changes, moves and removes tempo changes; bar 1 always keeps one', () => {
    let song = addTempoChange(emptySong(120), 8, 140);
    song = addTempoChange(song, 4, 100);
    expect(song.tempoChanges.map((change) => change.bar)).toEqual([0, 4, 8]);
    expect(tempoAt(song, 6)).toBe(100);

    song = setTempo(song, 4, 105);
    expect(tempoAt(song, 4)).toBe(105);

    song = moveTempoChange(song, 4, 8); // replaces the one at bar 9
    expect(song.tempoChanges).toEqual([
      { bar: 0, bpm: 120 },
      { bar: 8, bpm: 105 },
    ]);
    expect(moveTempoChange(song, 0, 3)).toBe(song);

    song = removeTempoChange(song, 8);
    expect(song.tempoChanges).toEqual([{ bar: 0, bpm: 120 }]);
    expect(removeTempoChange(song, 0)).toBe(song);
  });

  it('clamps tempos to 20 to 300 BPM', () => {
    expect(tempoAt(setTempo(emptySong(120), 0, 400), 0)).toBe(300);
  });
});

describe('time signatures and positions', () => {
  it('takes the time signature from the clips; a gap keeps the one before', () => {
    const song = songWith([0, 2], [2, 1, groove(1, sevenEight)], [5, 1]);
    expect(timeSignatureAt(song, 1)).toEqual(fourFour);
    expect(timeSignatureAt(song, 2)).toEqual(sevenEight);
    expect(timeSignatureAt(song, 4)).toEqual(sevenEight);
    expect(timeSignatureAt(song, 5)).toEqual(fourFour);
    expect(timeSignatureAt(emptySong(120), 3)).toEqual(fourFour);
  });

  it('turns a song tick into a fractional bar across time signatures', () => {
    const song = songWith([0, 1], [1, 1, groove(1, sevenEight)]);
    expect(barAtTick(song, 0)).toBe(0);
    expect(barAtTick(song, 1920)).toBe(0.5);
    expect(barAtTick(song, 3840 + 1680)).toBe(1.5);
    // Past the last clip the bars keep its time signature.
    expect(barAtTick(song, 3840 + 3360 + 3360)).toBe(3);
    expect(tickAtBar(song, 3)).toBe(3840 + 3360 + 3360);
  });

  it('finds the clip at a bar', () => {
    const song = songWith([2, 4]);
    expect(clipAt(song, 1)).toBeUndefined();
    expect(clipAt(song, 5)?.startBar).toBe(2);
  });
});

describe('loop range and the engine', () => {
  it('sets and clears the loop range within the song limit', () => {
    const song = setLoopRange(emptySong(120), { startBar: 2, endBar: 6 });
    expect(song.loopRange).toEqual({ startBar: 2, endBar: 6 });
    expect(setLoopRange(song, { startBar: 4, endBar: 4 }).loopRange).toBeNull();
    expect(setLoopRange(song, null).loopRange).toBeNull();
  });

  it('sends the engine only what it plays', () => {
    let song = songWith([0, 4]);
    song = addSection(song, 'verse', 0, 4);
    song = setLoopRange(song, { startBar: 0, endBar: 2 });
    const clip: Clip | undefined = song.clips[0];

    expect(toEngineSong(song)).toEqual({
      clips: [
        {
          startBar: 0,
          lengthBars: 4,
          groove: clip?.groove,
          fill: null,
          crashOnDownbeat: false,
        },
      ],
      tempoChanges: [{ bar: 0, bpm: 120 }],
      loopRange: { startBar: 0, endBar: 2 },
    });
  });
});

describe('moveClips', () => {
  it('moves the clips together and covers what is at the target', () => {
    const song = songWith([0, 2], [2, 2], [8, 4]);
    const ids = [song.clips[0]?.id ?? '', song.clips[1]?.id ?? ''];
    expect(layout(moveClips(song, ids, 6))).toEqual([
      [6, 2],
      [8, 2],
      [10, 2],
    ]);
  });

  it('stops at bar 1 and at the song limit', () => {
    const song = songWith([2, 2], [6, 2]);
    const ids = song.clips.map((clip) => clip.id);
    expect(layout(moveClips(song, ids, -5))).toEqual([
      [0, 2],
      [4, 2],
    ]);
    expect(layout(moveClips(song, ids, 5000))).toEqual([
      [994, 2],
      [998, 2],
    ]);
    expect(moveClips(song, ids, 0)).toBe(song);
  });
});

describe('meterChanges and songDurationSeconds', () => {
  it('lists where each time signature starts', () => {
    const song = songWith([0, 2], [2, 1, groove(1, sevenEight)], [3, 1, groove(1, sevenEight)]);
    expect(meterChanges(song)).toEqual([
      { bar: 0, tick: 0, timeSignature: fourFour },
      { bar: 2, tick: 7680, timeSignature: sevenEight },
    ]);
  });

  it('adds up the bars at their tempo', () => {
    // Two 4/4 bars at 120 BPM take 4 s; one 7/8 bar at 60 BPM takes 3.5 s.
    let song = songWith([0, 2], [2, 1, groove(1, sevenEight)]);
    song = addTempoChange(song, 2, 60);
    expect(songDurationSeconds(song)).toBeCloseTo(7.5);
    expect(songDurationSeconds(emptySong(120))).toBe(0);
  });
});
