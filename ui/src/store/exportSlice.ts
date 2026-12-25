import type { StateCreator } from 'zustand';
import type { ExportResult } from '../bridge/messages';
import type { AppState } from './appStore';

/** What the export dialog exports: the song (Arranger tab) or the pattern (Editor tab). */
export type ExportSubject = 'song' | 'pattern';

export type ExportStatus =
  | { kind: 'idle' }
  | { kind: 'starting' }
  | { kind: 'running'; fraction: number }
  | { kind: 'done'; path: string }
  | { kind: 'failed'; error: string };

export interface ExportSlice {
  /** The open export dialog, or null. */
  exportDialog: ExportSubject | null;
  exportStatus: ExportStatus;
  exportDialogOpened: (subject: ExportSubject) => void;
  exportDialogClosed: () => void;
  exportStarting: () => void;
  exportRunning: () => void;
  exportProgressed: (fraction: number) => void;
  /** The end of an export: written, cancelled (back to the form) or failed. */
  exportFinished: (result: ExportResult) => void;
}

export const createExportSlice: StateCreator<AppState, [], [], ExportSlice> = (set, get) => ({
  exportDialog: null,
  exportStatus: { kind: 'idle' },
  exportDialogOpened: (subject) => {
    if (get().exportStatus.kind === 'running') return;
    set({ exportDialog: subject, exportStatus: { kind: 'idle' } });
  },
  exportDialogClosed: () => {
    if (get().exportStatus.kind === 'running') return;
    set({ exportDialog: null, exportStatus: { kind: 'idle' } });
  },
  exportStarting: () => {
    set({ exportStatus: { kind: 'starting' } });
  },
  exportRunning: () => {
    set({ exportStatus: { kind: 'running', fraction: 0 } });
  },
  exportProgressed: (fraction) => {
    if (get().exportStatus.kind !== 'running') return;
    set({ exportStatus: { kind: 'running', fraction: Math.min(1, Math.max(0, fraction)) } });
  },
  exportFinished: (result) => {
    if (!result.ok) set({ exportStatus: { kind: 'failed', error: result.error } });
    else if (result.cancelled) set({ exportStatus: { kind: 'idle' } });
    else set({ exportStatus: { kind: 'done', path: 'path' in result ? result.path : '' } });
  },
});
