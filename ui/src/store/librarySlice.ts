import type { StateCreator } from 'zustand';
import type { GrooveLibrary, LibraryGroove, LibraryPreview } from '../bridge/messages';
import { noFilter, type LibraryFilter } from '../features/library/libraryModel';
import type { AppState } from './appStore';

export interface LibrarySlice {
  /** Mirror of the engine's library: shipped grooves first, then My grooves. */
  libraryGrooves: LibraryGroove[];
  libraryProblems: string[];
  /** The groove being previewed, or an empty string. */
  previewId: string;
  libraryFilter: LibraryFilter;
  /** The outcome of the last import, for example "Imported 2 grooves". */
  libraryNotice: string | null;
  /** Files the last import skipped, with the reason. */
  importErrors: string[];
  /** The last failed library action, if any. */
  libraryActionError: string | null;
  grooveLibraryReceived: (library: GrooveLibrary) => void;
  libraryPreviewReceived: (preview: LibraryPreview) => void;
  libraryFilterChanged: (change: Partial<LibraryFilter>) => void;
  importFinished: (imported: number, errors: string[]) => void;
  libraryActionFailed: (error: string) => void;
  libraryActionSucceeded: () => void;
}

export const createLibrarySlice: StateCreator<AppState, [], [], LibrarySlice> = (set, get) => ({
  libraryGrooves: [],
  libraryProblems: [],
  previewId: '',
  libraryFilter: noFilter,
  libraryNotice: null,
  importErrors: [],
  libraryActionError: null,
  grooveLibraryReceived: (library) => {
    set({ libraryGrooves: library.grooves, libraryProblems: library.problems });
  },
  libraryPreviewReceived: (preview) => {
    set({ previewId: preview.id });
  },
  libraryFilterChanged: (change) => {
    set({ libraryFilter: { ...get().libraryFilter, ...change } });
  },
  importFinished: (imported, errors) => {
    set({
      libraryNotice: imported === 1 ? 'Imported 1 groove' : `Imported ${String(imported)} grooves`,
      importErrors: errors,
      libraryActionError: null,
    });
  },
  libraryActionFailed: (error) => {
    set({ libraryActionError: error });
  },
  libraryActionSucceeded: () => {
    set({ libraryActionError: null });
  },
});
