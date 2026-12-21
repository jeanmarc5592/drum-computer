import { create } from 'zustand';
import { createConnectionSlice, type ConnectionSlice } from './connectionSlice';
import { createKitSlice, type KitSlice } from './kitSlice';

/** The whole UI state, composed from slices. Add new slices here. */
export type AppState = ConnectionSlice & KitSlice;

export const useAppStore = create<AppState>()((...args) => ({
  ...createConnectionSlice(...args),
  ...createKitSlice(...args),
}));
