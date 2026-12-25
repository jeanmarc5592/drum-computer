import { describe, expect, it } from 'vitest';
import { addSection, emptySong, newClip, placeClip, setLoopRange } from '../arranger/songModel';
import { newPattern } from '../editor/gridModel';
import { projectUiToJson, readProjectUi } from './projectModel';

const fourFour = { numerator: 4, denominator: 4 };

function roundTrip(value: unknown): Record<string, unknown> {
  return JSON.parse(JSON.stringify(value)) as Record<string, unknown>;
}

describe('readProjectUi', () => {
  it('starts a new project with an empty song and an empty 2-bar pattern', () => {
    const { ui, error } = readProjectUi({}, 140);
    expect(error).toBeNull();
    expect(ui.song).toEqual(emptySong(140));
    expect(ui.pattern).toEqual(newPattern(2, fourFour));
  });

  it('reads back what it wrote, with new ids', () => {
    const groove = { ...newPattern(1, fourFour), name: 'Verse' };
    const clip = newClip(groove, 0, { style: 'rock', part: 'verse' });
    let song = placeClip(emptySong(120), clip);
    song = setLoopRange(addSection(song, 'verse', 0, 4), { startBar: 0, endBar: 2 });
    const pattern = { ...newPattern(2, fourFour), name: 'Loose' };

    const { ui, error } = readProjectUi(roundTrip(projectUiToJson(song, pattern)), 120);
    expect(error).toBeNull();
    expect(ui.pattern).toEqual(pattern);
    expect(ui.song.clips[0]?.id).not.toBe(clip.id);
    expect({
      ...ui.song,
      clips: ui.song.clips.map((c) => ({ ...c, id: '' })),
      sections: ui.song.sections.map((s) => ({ ...s, id: '' })),
    }).toEqual({
      ...song,
      clips: song.clips.map((c) => ({ ...c, id: '' })),
      sections: song.sections.map((s) => ({ ...s, id: '' })),
    });
  });

  it('starts a part it cannot read empty and says which', () => {
    const { ui, error } = readProjectUi(
      { version: 1, song: { name: 'Broken', clips: 'x' }, pattern: { name: 3 } },
      120,
    );
    expect(ui.song).toEqual(emptySong(120));
    expect(ui.pattern).toEqual(newPattern(2, fourFour));
    expect(error).toBe("The project's song and pattern could not be read and start empty.");
  });

  it('reads back the pad names and starts without them', () => {
    const names = { 36: 'Main kick', 42: 'Hats' };
    const { ui, error } = readProjectUi(
      roundTrip(projectUiToJson(emptySong(120), null, names)),
      120,
    );
    expect(error).toBeNull();
    expect(ui.padNames).toEqual(names);
    expect(readProjectUi({}, 120).ui.padNames).toEqual({});
  });

  it('tidies pad names and refuses a broken list of them', () => {
    expect(readProjectUi({ padNames: { 36: '  Big   kick ', 38: '  ' } }, 120).ui.padNames).toEqual(
      { 36: 'Big kick' },
    );
    for (const padNames of [[1, 2], { 200: 'x' }, { 36: 7 }, 'Kick']) {
      const { ui, error } = readProjectUi({ padNames }, 120);
      expect(ui.padNames).toEqual({});
      expect(error).toContain('pad names');
    }
  });

  it('refuses the parts of a newer version', () => {
    expect(readProjectUi({ version: 2, song: emptySong(90) }, 120).error).toBe(
      'The project was saved by a newer version of the app.',
    );
  });

  it('refuses a song without a tempo at bar 0', () => {
    const song = { ...emptySong(120), tempoChanges: [{ bar: 4, bpm: 100 }] };
    expect(readProjectUi(roundTrip({ song }), 120).error).toContain('song');
  });
});
