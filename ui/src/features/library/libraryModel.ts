// Pure functions behind the groove library browser (docs/PLAN_M4.md).

import { songParts, type LibraryGroove, type TimeSignature } from '../../bridge/messages';

/** Which grooves to show; an empty string means "all". */
export interface LibraryFilter {
  search: string;
  style: string;
  part: string;
  /** For example "4/4". */
  timeSignature: string;
  /** "shipped" or "user". */
  source: string;
}

export const noFilter: LibraryFilter = {
  search: '',
  style: '',
  part: '',
  timeSignature: '',
  source: '',
};

export function timeSignatureLabel(timeSignature: TimeSignature): string {
  return `${String(timeSignature.numerator)}/${String(timeSignature.denominator)}`;
}

function partRank(part: string): number {
  const index = (songParts as readonly string[]).indexOf(part);
  return index === -1 ? songParts.length : index;
}

const collator = new Intl.Collator('en', { numeric: true, sensitivity: 'base' });

/** By style, then song part in song order, then name with numbers in numeric order. */
export function compareGrooves(a: LibraryGroove, b: LibraryGroove): number {
  return (
    collator.compare(a.style, b.style) ||
    partRank(a.part) - partRank(b.part) ||
    collator.compare(a.part, b.part) ||
    collator.compare(a.name, b.name) ||
    collator.compare(a.id, b.id)
  );
}

function matchesSearch(groove: LibraryGroove, search: string): boolean {
  const words = search.toLowerCase().split(/\s+/).filter(Boolean);
  const text = `${groove.name} ${groove.style} ${groove.part}`.toLowerCase();
  return words.every((word) => text.includes(word));
}

/** The grooves that match every part of the filter, sorted. */
export function filterGrooves(
  grooves: readonly LibraryGroove[],
  filter: LibraryFilter,
): LibraryGroove[] {
  return grooves
    .filter(
      (groove) =>
        matchesSearch(groove, filter.search) &&
        (filter.style === '' || groove.style === filter.style) &&
        (filter.part === '' || groove.part === filter.part) &&
        (filter.timeSignature === '' ||
          timeSignatureLabel(groove.timeSignature) === filter.timeSignature) &&
        (filter.source === '' || (filter.source === 'user') === (groove.source === 'user')),
    )
    .sort(compareGrooves);
}

/** Every style in the library, sorted. */
export function stylesOf(grooves: readonly LibraryGroove[]): string[] {
  return [...new Set(grooves.map((groove) => groove.style))].sort(collator.compare);
}

/** Every time signature in the library, sorted by numerator, then denominator. */
export function timeSignaturesOf(grooves: readonly LibraryGroove[]): string[] {
  const unique = new Map<string, TimeSignature>();
  for (const groove of grooves)
    unique.set(timeSignatureLabel(groove.timeSignature), groove.timeSignature);
  return [...unique.entries()]
    .sort(([, a], [, b]) => a.numerator - b.numerator || a.denominator - b.denominator)
    .map(([label]) => label);
}
