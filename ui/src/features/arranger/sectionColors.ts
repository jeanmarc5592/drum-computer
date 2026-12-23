import type { SectionType } from './songModel';

/** Warm tones by energy, so the song's shape reads at a glance (docs/BRAND.md). */
export const sectionColors: Record<SectionType, { background: string; text: string }> = {
  intro: { background: '#2E2E34', text: '#ECECEE' },
  ending: { background: '#2E2E34', text: '#ECECEE' },
  verse: { background: '#4A270D', text: '#FFD2B0' },
  chorus: { background: '#9C4A0E', text: '#FFFFFF' },
  bridge: { background: '#3A3A42', text: '#ECECEE' },
  breakdown: { background: '#6A3510', text: '#FFE3CC' },
};

/** Fills are striped so they stand out from grooves. */
export const fillBackground = 'repeating-linear-gradient(135deg, #2A1A0E 0 6px, #1F150C 6px 12px)';
