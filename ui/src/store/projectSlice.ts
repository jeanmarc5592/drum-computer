import type { StateCreator } from 'zustand';
import type { PadNames } from '../features/kit/padNames';
import type { EngineMixer, Pattern, ProjectInfo } from '../bridge/messages';
import type { Song } from '../features/arranger/songModel';
import type { AppState } from './appStore';

/** The UI's part of a project as it was when last saved or opened. */
export interface ProjectSnapshot {
  song: Song;
  pattern: Pattern | null;
  mixer: EngineMixer;
  padNames: PadNames;
}

export interface ProjectSlice {
  /** The app's view of the project: name, file and unsaved changes (kit and transport included). */
  projectInfo: ProjectInfo;
  /** The kit the open project names when it could not be found; null otherwise. */
  missingKit: string | null;
  /** A part of the opened project the UI could not read, if any. */
  projectError: string | null;
  projectInfoReceived: (info: ProjectInfo) => void;
  missingKitChanged: (path: string | null) => void;
  projectErrorChanged: (error: string | null) => void;
}

export const createProjectSlice: StateCreator<AppState, [], [], ProjectSlice> = (set) => ({
  projectInfo: { name: 'Untitled', path: '', dirty: false },
  missingKit: null,
  projectError: null,
  projectInfoReceived: (info) => {
    set({ projectInfo: info });
  },
  missingKitChanged: (path) => {
    set({ missingKit: path });
  },
  projectErrorChanged: (error) => {
    set({ projectError: error });
  },
});
