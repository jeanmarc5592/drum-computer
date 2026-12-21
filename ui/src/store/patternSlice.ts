import type { StateCreator } from 'zustand';
import type { Pattern } from '../bridge/messages';
import type { AppState } from './appStore';

export const maxUndoSteps = 100;

export interface PatternSlice {
  /** The pattern the editor shows; the UI owns it while editing (docs/PLAN_M3.md). */
  pattern: Pattern | null;
  /** Changed since it was loaded or saved. */
  patternEdited: boolean;
  /** Grid resolution in ticks. */
  resolutionTicks: number;
  undoStack: Pattern[];
  redoStack: Pattern[];
  /** The last failed attempt to send the pattern to the engine, if any. */
  patternSyncError: string | null;
  patternLoaded: (pattern: Pattern, edited: boolean) => void;
  patternChanged: (pattern: Pattern) => void;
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
  resolutionTicks: 240,
  undoStack: [],
  redoStack: [],
  patternSyncError: null,
  patternLoaded: (pattern, edited) => {
    set({ pattern, patternEdited: edited, undoStack: [], redoStack: [] });
  },
  patternChanged: (pattern) => {
    const { pattern: current, undoStack } = get();
    if (current === null || current === pattern) return;
    set({
      pattern,
      patternEdited: true,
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
