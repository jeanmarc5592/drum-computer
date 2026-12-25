import { create } from 'zustand';
import { createConnectionSlice, type ConnectionSlice } from './connectionSlice';
import { createExportSlice, type ExportSlice } from './exportSlice';
import { createGrooveSlice, type GrooveSlice } from './grooveSlice';
import { createKitSlice, type KitSlice } from './kitSlice';
import { createLibrarySlice, type LibrarySlice } from './librarySlice';
import { createMixerSlice, type MixerSlice } from './mixerSlice';
import { createProjectSlice, type ProjectSlice } from './projectSlice';
import { createPatternSlice, type PatternSlice } from './patternSlice';
import { createSongSlice, type SongSlice } from './songSlice';
import { createTransportSlice, type TransportSlice } from './transportSlice';

/** The whole UI state, composed from slices. Add new slices here. */
export type AppState = ConnectionSlice &
  KitSlice &
  GrooveSlice &
  TransportSlice &
  PatternSlice &
  LibrarySlice &
  SongSlice &
  MixerSlice &
  ExportSlice &
  ProjectSlice;

export const useAppStore = create<AppState>()((...args) => ({
  ...createConnectionSlice(...args),
  ...createKitSlice(...args),
  ...createGrooveSlice(...args),
  ...createTransportSlice(...args),
  ...createPatternSlice(...args),
  ...createLibrarySlice(...args),
  ...createSongSlice(...args),
  ...createMixerSlice(...args),
  ...createExportSlice(...args),
  ...createProjectSlice(...args),
}));
