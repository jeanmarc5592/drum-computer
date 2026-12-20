import { create } from 'zustand';
import { createConnectionSlice, type ConnectionSlice } from './connectionSlice';

/** The whole UI state, composed from slices. Add new slices here. */
export type AppState = ConnectionSlice;

export const useAppStore = create<AppState>()((...args) => ({
  ...createConnectionSlice(...args),
}));
