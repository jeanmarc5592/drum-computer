import { describe, expect, it } from 'vitest';
import type { LibraryGroove } from '../../bridge/messages';
import {
  compareGrooves,
  filterGrooves,
  noFilter,
  stylesOf,
  timeSignatureLabel,
  timeSignaturesOf,
} from './libraryModel';

function groove(id: string, overrides: Partial<LibraryGroove> = {}): LibraryGroove {
  return {
    id,
    name: id,
    style: 'Rock',
    part: 'Verse',
    bpm: 120,
    timeSignature: { numerator: 4, denominator: 4 },
    bars: 4,
    source: 'magenta',
    ...overrides,
  };
}

const grooves = [
  groove('rock-verse-10', { name: 'Rock verse 10' }),
  groove('rock-verse-2', { name: 'Rock verse 2' }),
  groove('rock-fill-1', { name: 'Rock fill 1', part: 'Fill', bars: 1 }),
  groove('blast', { name: 'Blast beat', style: 'Metal', part: 'Chorus', source: 'own' }),
  groove('waltz', {
    name: 'Metal waltz',
    style: 'Metal',
    timeSignature: { numerator: 3, denominator: 4 },
    source: 'own',
  }),
  groove('user-mine', { name: 'Mine', style: 'Doom', part: 'Intro', source: 'user' }),
];

describe('timeSignatureLabel', () => {
  it('writes numerator and denominator', () => {
    expect(timeSignatureLabel({ numerator: 7, denominator: 8 })).toBe('7/8');
  });
});

describe('filterGrooves', () => {
  it('sorts by style, part in song order and name with numbers in order', () => {
    expect(filterGrooves(grooves, noFilter).map((entry) => entry.id)).toEqual([
      'user-mine',
      'waltz',
      'blast',
      'rock-verse-2',
      'rock-verse-10',
      'rock-fill-1',
    ]);
  });

  it('matches every search word in name, style or part, ignoring case', () => {
    const search = (text: string) =>
      filterGrooves(grooves, { ...noFilter, search: text }).map((entry) => entry.id);
    expect(search('metal')).toEqual(['waltz', 'blast']);
    expect(search('ROCK fill')).toEqual(['rock-fill-1']);
    expect(search('  verse   10 ')).toEqual(['rock-verse-10']);
    expect(search('jazz')).toEqual([]);
  });

  it('filters by style, part, time signature and source', () => {
    const ids = (filter: Partial<typeof noFilter>) =>
      filterGrooves(grooves, { ...noFilter, ...filter }).map((entry) => entry.id);
    expect(ids({ style: 'Metal' })).toEqual(['waltz', 'blast']);
    expect(ids({ part: 'Fill' })).toEqual(['rock-fill-1']);
    expect(ids({ timeSignature: '3/4' })).toEqual(['waltz']);
    expect(ids({ source: 'user' })).toEqual(['user-mine']);
    expect(ids({ source: 'shipped' })).not.toContain('user-mine');
    expect(ids({ style: 'Metal', part: 'Chorus' })).toEqual(['blast']);
  });

  it('does not change the list it gets', () => {
    const copy = [...grooves];
    filterGrooves(grooves, noFilter);
    expect(grooves).toEqual(copy);
  });
});

describe('compareGrooves', () => {
  it('puts unknown parts after the song parts', () => {
    const odd = groove('odd', { part: 'Solo' });
    const ending = groove('ending', { part: 'Ending' });
    expect(compareGrooves(ending, odd)).toBeLessThan(0);
  });
});

describe('stylesOf and timeSignaturesOf', () => {
  it('lists each style once, sorted', () => {
    expect(stylesOf(grooves)).toEqual(['Doom', 'Metal', 'Rock']);
  });

  it('lists each time signature once, by numerator', () => {
    expect(
      timeSignaturesOf([
        ...grooves,
        groove('seven', { timeSignature: { numerator: 7, denominator: 8 } }),
      ]),
    ).toEqual(['3/4', '4/4', '7/8']);
  });
});
