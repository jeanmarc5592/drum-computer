// The UI's part of a project file (docs/PLAN_M6.md): the song, the editor's loose pattern and
// the user's own pad names (docs/PLAN_M7.md).
// The app stores it as it is and hands it back on open; the UI checks it here.

import { isPattern, songLimits, type Pattern } from '../../bridge/messages';
import { newPattern } from '../editor/gridModel';
import { normalizePadName, type PadNames } from '../kit/padNames';
import {
  emptySong,
  sectionTypes,
  withFreshIds,
  type Clip,
  type Section,
  type Song,
} from '../arranger/songModel';

export const projectUiVersion = 1;

export interface ProjectUi {
  song: Song;
  pattern: Pattern;
  padNames: PadNames;
}

/** What the UI writes into a project. */
export function projectUiToJson(
  song: Song,
  pattern: Pattern | null,
  padNames: PadNames = {},
): Record<string, unknown> {
  return { version: projectUiVersion, song, pattern, padNames };
}

/** Pad names by note; null when the value is not such a map. Names are normalised. */
function readPadNames(value: unknown): PadNames | null {
  if (!isRecord(value)) return null;
  const names: Partial<Record<number, string>> = {};
  for (const [key, name] of Object.entries(value)) {
    const note = Number(key);
    if (!isWhole(note, 0, 127) || typeof name !== 'string') return null;
    const normalized = normalizePadName(name);
    if (normalized !== null) names[note] = normalized;
  }
  return names;
}

function isRecord(value: unknown): value is Record<string, unknown> {
  return typeof value === 'object' && value !== null && !Array.isArray(value);
}

function isWhole(value: unknown, min: number, max: number): value is number {
  return typeof value === 'number' && Number.isInteger(value) && value >= min && value <= max;
}

function readClip(value: unknown): Clip | null {
  if (!isRecord(value)) return null;
  const { startBar, lengthBars, groove, fill, crashOnDownbeat, origin } = value;
  if (!isWhole(startBar, 0, songLimits.maxBars - 1) || !isWhole(lengthBars, 1, songLimits.maxBars))
    return null;
  if (!isPattern(groove) || (fill !== null && fill !== undefined && !isPattern(fill))) return null;
  if (typeof crashOnDownbeat !== 'boolean') return null;
  const clip: Clip = { id: '', startBar, lengthBars, groove, fill: fill ?? null, crashOnDownbeat };
  if (isRecord(origin) && typeof origin['style'] === 'string' && typeof origin['part'] === 'string')
    clip.origin = { style: origin['style'], part: origin['part'] };
  return clip;
}

function readSection(value: unknown): Section | null {
  if (!isRecord(value)) return null;
  const { type, name, startBar, lengthBars } = value;
  const knownType = sectionTypes.find((candidate) => candidate === type);
  if (knownType === undefined || typeof name !== 'string') return null;
  if (!isWhole(startBar, 0, songLimits.maxBars - 1) || !isWhole(lengthBars, 1, songLimits.maxBars))
    return null;
  return { id: '', type: knownType, name, startBar, lengthBars };
}

function readSong(value: unknown): Song | null {
  if (!isRecord(value) || typeof value['name'] !== 'string') return null;
  const { clips, sections, tempoChanges, loopRange } = value;
  if (!Array.isArray(clips) || !Array.isArray(sections) || !Array.isArray(tempoChanges))
    return null;

  const readClips = clips.map(readClip);
  const readSections = sections.map(readSection);
  if (readClips.includes(null) || readSections.includes(null)) return null;

  const tempos = tempoChanges.filter(
    (change): change is { bar: number; bpm: number } =>
      isRecord(change) &&
      isWhole(change['bar'], 0, songLimits.maxBars - 1) &&
      typeof change['bpm'] === 'number',
  );
  if (tempos.length !== tempoChanges.length || tempos[0]?.bar !== 0) return null;

  let range: Song['loopRange'] = null;
  if (loopRange !== null && loopRange !== undefined) {
    if (
      !isRecord(loopRange) ||
      !isWhole(loopRange['startBar'], 0, songLimits.maxBars - 1) ||
      !isWhole(loopRange['endBar'], 1, songLimits.maxBars) ||
      loopRange['endBar'] <= loopRange['startBar']
    )
      return null;
    range = { startBar: loopRange['startBar'], endBar: loopRange['endBar'] };
  }

  return withFreshIds({
    name: value['name'],
    clips: readClips.filter((clip): clip is Clip => clip !== null),
    sections: readSections.filter((section): section is Section => section !== null),
    tempoChanges: tempos.map(({ bar, bpm }) => ({ bar, bpm })),
    loopRange: range,
  });
}

export interface ProjectUiReadResult {
  ui: ProjectUi;
  /** Set when a part could not be read and starts empty instead. */
  error: string | null;
}

/** Reads the UI's part of a project. An empty object is a new project: an empty song and an
    empty 2-bar pattern. A part that cannot be read starts empty and is named in the error. */
export function readProjectUi(value: Record<string, unknown>, bpm: number): ProjectUiReadResult {
  const defaults: ProjectUi = {
    song: emptySong(bpm),
    pattern: newPattern(2, { numerator: 4, denominator: 4 }),
    padNames: {},
  };
  const problems: string[] = [];

  if (typeof value['version'] === 'number' && value['version'] > projectUiVersion)
    return { ui: defaults, error: 'The project was saved by a newer version of the app.' };

  let song = defaults.song;
  if (value['song'] !== undefined) {
    const read = readSong(value['song']);
    if (read === null) problems.push('song');
    else song = read;
  }

  let pattern = defaults.pattern;
  if (value['pattern'] !== undefined && value['pattern'] !== null) {
    if (isPattern(value['pattern'])) pattern = value['pattern'];
    else problems.push('pattern');
  }

  let padNames = defaults.padNames;
  if (value['padNames'] !== undefined) {
    const read = readPadNames(value['padNames']);
    if (read === null) problems.push('pad names');
    else padNames = read;
  }

  return {
    ui: { song, pattern, padNames },
    error:
      problems.length === 0
        ? null
        : `The project's ${problems.join(' and ')} could not be read and start${problems.length === 1 ? 's' : ''} empty.`,
  };
}
