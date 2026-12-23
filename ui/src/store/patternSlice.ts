import type { StateCreator } from 'zustand';
import type { Pattern } from '../bridge/messages';
import type { AppState } from './appStore';

export const maxUndoSteps = 100;

/** The editor's loose pattern with its history, kept while a clip is open (docs/PLAN_M5.md). */
export interface PatternStash {
  pattern: Pattern | null;
  edited: boolean;
  undoStack: Pattern[];
  redoStack: Pattern[];
}

export interface PatternSlice {
  /** The pattern the editor shows; the UI owns it while editing (docs/PLAN_M3.md). */
  pattern: Pattern | null;
  /** Changed since it was loaded or saved. */
  patternEdited: boolean;
  /** Grid resolution in ticks. */
  resolutionTicks: number;
  /** The selected hits, by tick and note (see features/editor/hitSelection.ts). */
  hitSelection: string[];
  hitSelectionChanged: (keys: string[]) => void;
  undoStack: Pattern[];
  redoStack: Pattern[];
  /** The last failed attempt to send the pattern to the engine, if any. */
  patternSyncError: string | null;
  patternLoaded: (pattern: Pattern, edited: boolean) => void;
  /** Puts back an editor state stashed while a clip was open. */
  patternRestored: (stash: PatternStash) => void;
  /** Edits with the same group (one drag) share an undo step. */
  patternChanged: (pattern: Pattern, options?: { group?: string }) => void;
  /** The group of the last edit, if it had one. */
  lastEditGroup: string | null;
  patternSaved: (name: string) => void;
  undo: () => void;
  redo: () => void;
  resolutionChanged: (ticks: number) => void;
  patternSyncFailed: (error: string) => void;
  patternSyncSucceeded: () => void;
}

export const createPatternSlice: StateCreator<AppState, [], [], PatternSlice> = (set, get) => ({
  pattern: null,
  patternEdited: false,
  lastEditGroup: null,
  resolutionTicks: 240,
  hitSelection: [],
  hitSelectionChanged: (keys) => {
    set({ hitSelection: keys });
  },
  undoStack: [],
  redoStack: [],
  patternSyncError: null,
  patternLoaded: (pattern, edited) => {
    set({
      pattern,
      patternEdited: edited,
      undoStack: [],
      redoStack: [],
      lastEditGroup: null,
      hitSelection: [],
    });
  },
  patternRestored: (stash) => {
    set({
      pattern: stash.pattern,
      patternEdited: stash.edited,
      undoStack: stash.undoStack,
      redoStack: stash.redoStack,
      lastEditGroup: null,
      hitSelection: [],
    });
  },
  patternChanged: (pattern, options) => {
    const { pattern: current, undoStack, lastEditGroup } = get();
    if (current === null || current === pattern) return;
    const group = options?.group ?? null;
    if (group !== null && group === lastEditGroup) {
      set({ pattern, patternEdited: true, redoStack: [] });
      return;
    }
    set({
      pattern,
      patternEdited: true,
      lastEditGroup: group,
      undoStack: [...undoStack, current].slice(-maxUndoSteps),
      redoStack: [],
    });
  },
  patternSaved: (name) => {
    const { pattern } = get();
    if (pattern !== null) set({ pattern: { ...pattern, name }, patternEdited: false });
  },
  undo: () => {
    const { pattern, undoStack, redoStack } = get();
    const previous = undoStack.at(-1);
    if (pattern === null || previous === undefined) return;
    set({
      pattern: previous,
      patternEdited: true,
      lastEditGroup: null,
      undoStack: undoStack.slice(0, -1),
      redoStack: [...redoStack, pattern],
    });
  },
  redo: () => {
    const { pattern, undoStack, redoStack } = get();
    const next = redoStack.at(-1);
    if (pattern === null || next === undefined) return;
    set({
      pattern: next,
      patternEdited: true,
      lastEditGroup: null,
      undoStack: [...undoStack, pattern],
      redoStack: redoStack.slice(0, -1),
    });
  },
  resolutionChanged: (ticks) => {
    set({ resolutionTicks: ticks });
  },
  patternSyncFailed: (error) => {
    set({ patternSyncError: error });
  },
  patternSyncSucceeded: () => {
    set({ patternSyncError: null });
  },
});
