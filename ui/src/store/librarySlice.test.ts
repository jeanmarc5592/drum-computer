import { describe, expect, it } from 'vitest';
import { useAppStore } from './appStore';

describe('librarySlice', () => {
  it('starts empty, without a preview', () => {
    const state = useAppStore.getState();
    expect(state.libraryGrooves).toEqual([]);
    expect(state.previewId).toBe('');
    expect(state.libraryFilter.search).toBe('');
  });

  it('mirrors the library and the preview from the engine', () => {
    const groove = {
      id: 'blast',
      name: 'Blast',
      style: 'Metal',
      part: 'Chorus',
      bpm: 200,
      timeSignature: { numerator: 4, denominator: 4 },
      bars: 2,
      source: 'own' as const,
    };
    useAppStore.getState().grooveLibraryReceived({ grooves: [groove], problems: ['p'] });
    useAppStore.getState().libraryPreviewReceived({ id: 'blast' });

    const state = useAppStore.getState();
    expect(state.libraryGrooves).toEqual([groove]);
    expect(state.libraryProblems).toEqual(['p']);
    expect(state.previewId).toBe('blast');
  });

  it('changes only the given filter fields', () => {
    useAppStore.getState().libraryFilterChanged({ style: 'Metal' });
    useAppStore.getState().libraryFilterChanged({ search: 'blast' });
    expect(useAppStore.getState().libraryFilter).toMatchObject({
      style: 'Metal',
      search: 'blast',
      part: '',
    });
  });

  it('records the outcome of an import', () => {
    useAppStore.getState().libraryActionFailed('earlier failure');
    useAppStore.getState().importFinished(1, []);
    expect(useAppStore.getState().libraryNotice).toBe('Imported 1 groove');
    expect(useAppStore.getState().libraryActionError).toBeNull();

    useAppStore.getState().importFinished(3, ['bad.mid: not a groove']);
    expect(useAppStore.getState().libraryNotice).toBe('Imported 3 grooves');
    expect(useAppStore.getState().importErrors).toEqual(['bad.mid: not a groove']);
  });
});
