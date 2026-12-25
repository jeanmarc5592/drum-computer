import type { StateCreator } from 'zustand';
import { emptySong, type Song } from '../features/arranger/songModel';
import type { AppState } from './appStore';
import { maxUndoSteps, type PatternStash } from './patternSlice';

export type WorkTab = 'editor' | 'arranger' | 'mixer';

/** What Play plays: the editor's pattern or the song. The Mixer tab keeps the last one. */
export type PlaySource = 'pattern' | 'song';

/** What the arranger has selected: clips, one section or one tempo change. */
export type SongSelection =
  | { kind: 'clips'; ids: string[] }
  | { kind: 'section'; id: string }
  | { kind: 'tempo'; bar: number }
  | null;

/** A library groove being dragged towards the Grooves lane. */
export interface LibraryDrag {
  id: string;
  name: string;
  clientX: number;
  clientY: number;
}

/** Pixels per bar in the arranger (docs/PLAN_M5.md). */
export const arrangerZoom = { min: 8, max: 64, default: 20 } as const;

export interface SongSlice {
  /** The song the arranger shows; the UI owns it (docs/PLAN_M5.md). */
  song: Song;
  songUndoStack: Song[];
  songRedoStack: Song[];
  /** The group of the last song edit, if it had one. */
  lastSongEditGroup: string | null;
  songSelection: SongSelection;
  /** The bar Play starts the song from. */
  songStartBar: number;
  /** Pixels per bar. */
  arrangerZoom: number;
  followPlayhead: boolean;
  workTab: WorkTab;
  playSource: PlaySource;
  /** The clip the editor shows, or null for the loose pattern. */
  openClipId: string | null;
  /** The editor's loose pattern while a clip is open. */
  looseEditor: PatternStash | null;
  libraryDrag: LibraryDrag | null;
  /** The last failed attempt to send the song to the engine, if any. */
  songSyncError: string | null;
  /** Edits with the same group (one drag, one editor visit) share an undo step. */
  songChanged: (song: Song, options?: { group?: string }) => void;
  songUndo: () => void;
  songRedo: () => void;
  songSelectionChanged: (selection: SongSelection) => void;
  songStartBarChanged: (bar: number) => void;
  arrangerZoomChanged: (pixelsPerBar: number) => void;
  followPlayheadChanged: (follow: boolean) => void;
  workTabChanged: (tab: WorkTab) => void;
  clipOpened: (id: string | null) => void;
  looseEditorStashed: (stash: PatternStash | null) => void;
  libraryDragged: (drag: LibraryDrag | null) => void;
  songSyncFailed: (error: string) => void;
  songSyncSucceeded: () => void;
  /** A project replaced the song: its history, selection and open clip go. */
  songReplaced: (song: Song) => void;
}

/** Drops the parts of the selection that the song no longer has. */
function validSelection(song: Song, selection: SongSelection): SongSelection {
  if (selection === null) return null;
  switch (selection.kind) {
    case 'clips': {
      const ids = selection.ids.filter((id) => song.clips.some((clip) => clip.id === id));
      return ids.length === 0 ? null : { kind: 'clips', ids };
    }
    case 'section':
      return song.sections.some((section) => section.id === selection.id) ? selection : null;
    case 'tempo':
      return song.tempoChanges.some((change) => change.bar === selection.bar) ? selection : null;
  }
}

export const createSongSlice: StateCreator<AppState, [], [], SongSlice> = (set, get) => ({
  song: emptySong(120),
  songUndoStack: [],
  songRedoStack: [],
  lastSongEditGroup: null,
  songSelection: null,
  songStartBar: 0,
  arrangerZoom: arrangerZoom.default,
  followPlayhead: true,
  workTab: 'editor',
  playSource: 'pattern',
  openClipId: null,
  looseEditor: null,
  libraryDrag: null,
  songSyncError: null,
  songChanged: (song, options) => {
    const { song: current, songUndoStack, lastSongEditGroup, songSelection } = get();
    if (song === current) return;
    const group = options?.group ?? null;
    const selection = validSelection(song, songSelection);
    if (group !== null && group === lastSongEditGroup) {
      set({ song, songRedoStack: [], songSelection: selection });
      return;
    }
    set({
      song,
      lastSongEditGroup: group,
      songUndoStack: [...songUndoStack, current].slice(-maxUndoSteps),
      songRedoStack: [],
      songSelection: selection,
    });
  },
  songUndo: () => {
    const { song, songUndoStack, songRedoStack, songSelection } = get();
    const previous = songUndoStack.at(-1);
    if (previous === undefined) return;
    set({
      song: previous,
      lastSongEditGroup: null,
      songUndoStack: songUndoStack.slice(0, -1),
      songRedoStack: [...songRedoStack, song],
      songSelection: validSelection(previous, songSelection),
    });
  },
  songRedo: () => {
    const { song, songUndoStack, songRedoStack, songSelection } = get();
    const next = songRedoStack.at(-1);
    if (next === undefined) return;
    set({
      song: next,
      lastSongEditGroup: null,
      songUndoStack: [...songUndoStack, song],
      songRedoStack: songRedoStack.slice(0, -1),
      songSelection: validSelection(next, songSelection),
    });
  },
  songSelectionChanged: (selection) => {
    set({ songSelection: validSelection(get().song, selection) });
  },
  songStartBarChanged: (bar) => {
    set({ songStartBar: Math.max(0, Math.round(bar)) });
  },
  arrangerZoomChanged: (pixelsPerBar) => {
    set({
      arrangerZoom: Math.min(arrangerZoom.max, Math.max(arrangerZoom.min, pixelsPerBar)),
    });
  },
  followPlayheadChanged: (follow) => {
    set({ followPlayhead: follow });
  },
  songReplaced: (song) => {
    set({
      song,
      songUndoStack: [],
      songRedoStack: [],
      lastSongEditGroup: null,
      songSelection: null,
      songStartBar: 0,
      openClipId: null,
      looseEditor: null,
    });
  },
  workTabChanged: (tab) => {
    if (tab === 'mixer') set({ workTab: tab });
    else set({ workTab: tab, playSource: tab === 'arranger' ? 'song' : 'pattern' });
  },
  clipOpened: (id) => {
    set({ openClipId: id });
  },
  looseEditorStashed: (stash) => {
    set({ looseEditor: stash });
  },
  libraryDragged: (drag) => {
    set({ libraryDrag: drag });
  },
  songSyncFailed: (error) => {
    set({ songSyncError: error });
  },
  songSyncSucceeded: () => {
    set({ songSyncError: null });
  },
});
