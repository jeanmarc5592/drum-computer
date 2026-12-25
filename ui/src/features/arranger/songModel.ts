// Pure functions behind the song arranger (docs/PLAN_M5.md). Songs are never changed in place:
// every edit returns a new song, or the same one when nothing changes. Bars are zero-based.

import {
  libraryLimits,
  patternLimits,
  songLimits,
  transportLimits,
  type BarRange,
  type EngineSong,
  type Pattern,
  type TempoChange,
  type TimeSignature,
} from '../../bridge/messages';
import { barCount, ticksPerBar } from '../editor/gridModel';

export const sectionTypes = ['intro', 'verse', 'chorus', 'bridge', 'breakdown', 'ending'] as const;
export type SectionType = (typeof sectionTypes)[number];

export const sectionLabels: Record<SectionType, string> = {
  intro: 'Intro',
  verse: 'Verse',
  chorus: 'Chorus',
  bridge: 'Bridge',
  breakdown: 'Breakdown',
  ending: 'Ending',
};

export const maxSectionNameLength = 40;

/** Where a clip's groove came from in the library, for its label and colour. */
export interface ClipOrigin {
  style: string;
  part: string;
}

export interface Clip {
  id: string;
  startBar: number;
  lengthBars: number;
  /** The clip's own copy; it loops until lengthBars is full. */
  groove: Pattern;
  /** Replaces the clip's last bars; shorter than the clip, in the groove's time signature. */
  fill: Pattern | null;
  crashOnDownbeat: boolean;
  origin?: ClipOrigin;
}

export interface Section {
  id: string;
  type: SectionType;
  name: string;
  startBar: number;
  lengthBars: number;
}

export interface Song {
  name: string;
  /** Sorted by startBar, never overlapping. */
  clips: Clip[];
  /** Sorted by startBar, never overlapping. */
  sections: Section[];
  /** Sorted, at most one per bar, bar 0 always present. */
  tempoChanges: TempoChange[];
  loopRange: BarRange | null;
}

const defaultTimeSignature: TimeSignature = { numerator: 4, denominator: 4 };

let lastId = 0;

function makeId(prefix: string): string {
  lastId += 1;
  return `${prefix}-${String(lastId)}`;
}

function clamp(value: number, min: number, max: number): number {
  return Math.min(max, Math.max(min, value));
}

function clampTempo(bpm: number): number {
  return clamp(bpm, transportLimits.minBpm, transportLimits.maxBpm);
}

/** The song with new ids for its clips and sections, so a song read from a file never shares
    ids with clips made later. */
export function withFreshIds(song: Song): Song {
  return {
    ...song,
    clips: song.clips.map((clip) => ({ ...clip, id: makeId('clip') })),
    sections: song.sections.map((section) => ({ ...section, id: makeId('section') })),
  };
}

export function emptySong(bpm: number): Song {
  return {
    name: 'Untitled song',
    clips: [],
    sections: [],
    tempoChanges: [{ bar: 0, bpm: clampTempo(bpm) }],
    loopRange: null,
  };
}

function endOf(item: { startBar: number; lengthBars: number }): number {
  return item.startBar + item.lengthBars;
}

/** The bar after the last clip. */
export function songLengthBars(song: Song): number {
  return song.clips.reduce((end, clip) => Math.max(end, endOf(clip)), 0);
}

function sameTimeSignature(a: TimeSignature, b: TimeSignature): boolean {
  return a.numerator === b.numerator && a.denominator === b.denominator;
}

/** A clip with a copy of the groove, as long as the groove. */
export function newClip(groove: Pattern, startBar: number, origin?: ClipOrigin): Clip {
  return {
    id: makeId('clip'),
    startBar,
    lengthBars: clamp(barCount(groove), 1, songLimits.maxClipBars),
    groove: { ...groove, hits: groove.hits.map((hit) => ({ ...hit })) },
    fill: null,
    crashOnDownbeat: false,
    ...(origin === undefined ? {} : { origin: { ...origin } }),
  };
}

/** The groove as it sounds from bar offsetBars of the clip on, so a cut clip plays on unchanged. */
function rotateGroove(groove: Pattern, offsetBars: number): Pattern {
  const shift = (offsetBars % barCount(groove)) * ticksPerBar(groove.timeSignature);
  if (shift === 0) return groove;
  const length = groove.lengthInTicks;
  const hits = groove.hits
    .map((hit) => ({ ...hit, tick: (hit.tick - shift + length) % length }))
    .sort((a, b) => a.tick - b.tick);
  return { ...groove, hits };
}

function fillFits(fill: Pattern | null, clip: Clip): boolean {
  return (
    fill === null ||
    (sameTimeSignature(fill.timeSignature, clip.groove.timeSignature) &&
      barCount(fill) < clip.lengthBars)
  );
}

/** The part of a clip from bar `from` to bar `to` (song bars), or null if nothing is left. */
function clipPart(clip: Clip, from: number, to: number, id: string): Clip | null {
  const start = Math.max(from, clip.startBar);
  const end = Math.min(to, endOf(clip));
  if (end <= start) return null;
  const part: Clip = {
    ...clip,
    id,
    startBar: start,
    lengthBars: end - start,
    groove: rotateGroove(clip.groove, start - clip.startBar),
    crashOnDownbeat: clip.crashOnDownbeat && start === clip.startBar,
    fill: end === endOf(clip) ? clip.fill : null,
  };
  return fillFits(part.fill, part) ? part : { ...part, fill: null };
}

function byStart<T extends { startBar: number }>(items: T[]): T[] {
  return [...items].sort((a, b) => a.startBar - b.startBar);
}

/** Removes the bars from..to from the items; an item cut in two keeps its id on the left part. */
function coverRange<T extends { id: string; startBar: number; lengthBars: number }>(
  items: T[],
  from: number,
  to: number,
  part: (item: T, from: number, to: number, id: string) => T | null,
): T[] {
  return items.flatMap((item) => {
    if (endOf(item) <= from || item.startBar >= to) return [item];
    const left = part(item, item.startBar, from, item.id);
    const right = part(item, to, endOf(item), left === null ? item.id : makeId('clip'));
    return [left, right].filter((piece): piece is T => piece !== null);
  });
}

function fitsSong(item: { startBar: number; lengthBars: number }): boolean {
  return item.startBar >= 0 && item.lengthBars >= 1 && endOf(item) <= songLimits.maxBars;
}

/** Puts the clip on the timeline (in place of any clip with its id); it covers what is there. */
export function placeClip(song: Song, clip: Clip): Song {
  if (!fitsSong(clip)) return song;
  const others = song.clips.filter((other) => other.id !== clip.id);
  const covered = coverRange(others, clip.startBar, endOf(clip), clipPart);
  return { ...song, clips: byStart([...covered, clip]) };
}

function findClip(song: Song, id: string): Clip | undefined {
  return song.clips.find((clip) => clip.id === id);
}

/** Moves the clips by the same number of bars, as far as bar 1 and the song limit allow. */
export function moveClips(song: Song, ids: string[], deltaBars: number): Song {
  const moving = song.clips.filter((clip) => ids.includes(clip.id));
  const first = moving[0];
  if (first === undefined) return song;
  const last = Math.max(...moving.map(endOf));
  const delta = clamp(Math.round(deltaBars), -first.startBar, songLimits.maxBars - last);
  if (delta === 0) return song;
  const rest = { ...song, clips: song.clips.filter((clip) => !ids.includes(clip.id)) };
  return moving.reduce(
    (next, clip) => placeClip(next, { ...clip, startBar: clip.startBar + delta }),
    rest,
  );
}

export function moveClip(song: Song, id: string, startBar: number): Song {
  const clip = findClip(song, id);
  if (clip === undefined) return song;
  const start = clamp(Math.round(startBar), 0, songLimits.maxBars - clip.lengthBars);
  if (start === clip.startBar) return song;
  return placeClip(song, { ...clip, startBar: start });
}

export function resizeClip(song: Song, id: string, lengthBars: number): Song {
  const clip = findClip(song, id);
  if (clip === undefined) return song;
  const length = clamp(
    Math.round(lengthBars),
    1,
    Math.min(songLimits.maxClipBars, songLimits.maxBars - clip.startBar),
  );
  if (length === clip.lengthBars) return song;
  const resized = { ...clip, lengthBars: length };
  return placeClip(song, fillFits(resized.fill, resized) ? resized : { ...resized, fill: null });
}

/** Copies the clips, as one block, directly after the last of them. */
export function duplicateClips(song: Song, ids: string[]): { song: Song; ids: string[] } {
  const clips = song.clips.filter((clip) => ids.includes(clip.id));
  const first = clips[0];
  if (first === undefined) return { song, ids: [] };
  const offset = Math.max(...clips.map(endOf)) - first.startBar;
  let next = song;
  const copies: string[] = [];
  for (const clip of clips) {
    const copy = { ...clip, id: makeId('clip'), startBar: clip.startBar + offset };
    const placed = placeClip(next, copy);
    if (placed !== next) copies.push(copy.id);
    next = placed;
  }
  return { song: next, ids: copies };
}

export function removeClips(song: Song, ids: string[]): Song {
  const clips = song.clips.filter((clip) => !ids.includes(clip.id));
  return clips.length === song.clips.length ? song : { ...song, clips };
}

function updateClip(song: Song, id: string, change: (clip: Clip) => Clip | null): Song {
  const clip = findClip(song, id);
  if (clip === undefined) return song;
  const changed = change(clip);
  if (changed === null) return song;
  return { ...song, clips: song.clips.map((other) => (other.id === id ? changed : other)) };
}

/** Sets or removes the fill; one that is not shorter than the clip or in its time signature is
    refused. */
export function setClipFill(song: Song, id: string, fill: Pattern | null): Song {
  return updateClip(song, id, (clip) => (fillFits(fill, clip) ? { ...clip, fill } : null));
}

/** Renames the clip's groove; an empty name is refused, a long one is cut to 100 characters. */
export function renameClip(song: Song, id: string, name: string): Song {
  const trimmed = name.trim().slice(0, libraryLimits.maxNameLength);
  return updateClip(song, id, (clip) =>
    trimmed === '' || trimmed === clip.groove.name
      ? null
      : { ...clip, groove: { ...clip.groove, name: trimmed } },
  );
}

export function setClipCrash(song: Song, id: string, crashOnDownbeat: boolean): Song {
  return updateClip(song, id, (clip) => ({ ...clip, crashOnDownbeat }));
}

/** Gives the clip an edited groove. A clip as long as its groove follows the groove's length. */
export function updateClipGroove(song: Song, id: string, groove: Pattern): Song {
  const clip = findClip(song, id);
  if (clip === undefined || clip.groove === groove) return song;
  const followsGroove = clip.lengthBars === barCount(clip.groove);
  const lengthBars = followsGroove
    ? clamp(
        barCount(groove),
        1,
        Math.min(songLimits.maxClipBars, songLimits.maxBars - clip.startBar),
      )
    : clip.lengthBars;
  const updated = { ...clip, groove, lengthBars };
  return placeClip(song, fillFits(updated.fill, updated) ? updated : { ...updated, fill: null });
}

export function clipAt(song: Song, bar: number): Clip | undefined {
  return song.clips.find((clip) => clip.startBar <= bar && bar < endOf(clip));
}

// Sections ------------------------------------------------------------------------------------

function sectionPart(section: Section, from: number, to: number, id: string): Section | null {
  const start = Math.max(from, section.startBar);
  const end = Math.min(to, endOf(section));
  return end <= start ? null : { ...section, id, startBar: start, lengthBars: end - start };
}

function nextSectionName(sections: Section[], type: SectionType): string {
  const label = sectionLabels[type];
  const used = sections
    .filter((section) => section.type === type)
    .map((section) => Number(section.name.slice(label.length + 1)))
    .filter((number) => Number.isInteger(number));
  const count = sections.filter((section) => section.type === type).length;
  return `${label} ${String(Math.max(count, ...used) + 1)}`;
}

function placeSection(song: Song, section: Section): Song {
  if (!fitsSong(section)) return song;
  const others = song.sections.filter((other) => other.id !== section.id);
  const covered = coverRange(others, section.startBar, endOf(section), sectionPart);
  return { ...song, sections: byStart([...covered, section]) };
}

/** Adds a section named after its type ("Verse 2"); it covers the sections there. */
export function addSection(
  song: Song,
  type: SectionType,
  startBar: number,
  lengthBars: number,
): Song {
  return placeSection(song, {
    id: makeId('section'),
    type,
    name: nextSectionName(song.sections, type),
    startBar,
    lengthBars,
  });
}

export function renameSection(song: Song, id: string, name: string): Song {
  const trimmed = name.trim().slice(0, maxSectionNameLength);
  if (trimmed === '') return song;
  return {
    ...song,
    sections: song.sections.map((section) =>
      section.id === id ? { ...section, name: trimmed } : section,
    ),
  };
}

export function sectionAt(song: Song, bar: number): Section | undefined {
  return song.sections.find((section) => section.startBar <= bar && bar < endOf(section));
}

/** Cuts the clips that cross the bar, so ranges can be moved with whole clips. */
function splitClipsAt(clips: Clip[], bar: number): Clip[] {
  return clips.flatMap((clip) => {
    if (clip.startBar >= bar || endOf(clip) <= bar) return [clip];
    return [
      clipPart(clip, clip.startBar, bar, clip.id),
      clipPart(clip, bar, endOf(clip), makeId('clip')),
    ].filter((piece): piece is Clip => piece !== null);
  });
}

interface RangeContent {
  clips: Clip[];
  /** Relative to the range's start; the first is at 0. */
  tempo: TempoChange[];
}

function contentOf(song: Song, from: number, to: number): RangeContent {
  const clips = splitClipsAt(splitClipsAt(song.clips, from), to)
    .filter((clip) => clip.startBar >= from && endOf(clip) <= to)
    .map((clip) => ({ ...clip, startBar: clip.startBar - from }));
  const tempo = [
    { bar: 0, bpm: tempoAt(song, from) },
    ...song.tempoChanges
      .filter((change) => change.bar > from && change.bar < to)
      .map((change) => ({ ...change, bar: change.bar - from })),
  ];
  return { clips, tempo };
}

/** Tempo changes sorted, the last one per bar kept. */
function normalizedTempo(changes: TempoChange[]): TempoChange[] {
  const byBar = new Map<number, number>();
  for (const change of changes) byBar.set(change.bar, change.bpm);
  return [...byBar.entries()].map(([bar, bpm]) => ({ bar, bpm })).sort((a, b) => a.bar - b.bar);
}

function tempoIn(changes: TempoChange[], bar: number): number {
  let bpm = changes[0]?.bpm ?? 120;
  for (const change of changes) if (change.bar <= bar) bpm = change.bpm;
  return bpm;
}

/** Adds a change unless that tempo is already in force there. */
function withTempo(changes: TempoChange[], bar: number, bpm: number): TempoChange[] {
  return tempoIn(changes, bar) === bpm ? changes : normalizedTempo([...changes, { bar, bpm }]);
}

/** Takes the bars from..to out of the song, closing the gap or leaving it empty. The bars after
    the range keep their tempo. */
function removeRange(song: Song, from: number, to: number, closeGap: boolean): Song {
  const length = to - from;
  const shift = (bar: number) => (closeGap && bar >= to ? bar - length : bar);
  const clips = splitClipsAt(splitClipsAt(song.clips, from), to)
    .filter((clip) => clip.startBar < from || clip.startBar >= to)
    .map((clip) => ({ ...clip, startBar: shift(clip.startBar) }));
  const sections = coverRange(song.sections, from, to, sectionPart).map((section) => ({
    ...section,
    startBar: shift(section.startBar),
  }));
  const tempoAfter = tempoAt(song, to);
  const kept = song.tempoChanges
    .filter((change) => change.bar < from || change.bar >= to)
    .map((change) => ({ ...change, bar: shift(change.bar) }));
  return {
    ...song,
    clips,
    sections,
    tempoChanges: withTempo(kept, closeGap ? from : to, tempoAfter),
  };
}

/** Puts content of `length` bars at `at`, covering what is there or pushing it right. */
function insertRange(
  song: Song,
  at: number,
  length: number,
  content: RangeContent,
  pushRight: boolean,
): Song {
  const end = at + length;
  const shift = (bar: number) => (pushRight && bar >= at ? bar + length : bar);
  const split = splitClipsAt(song.clips, at);
  const clips = (pushRight ? split : coverRange(split, at, end, clipPart)).map((clip) => ({
    ...clip,
    startBar: shift(clip.startBar),
  }));
  const sections = pushRight
    ? coverRange(song.sections, at, at, sectionPart).map((section) => ({
        ...section,
        startBar: shift(section.startBar),
      }))
    : coverRange(song.sections, at, end, sectionPart);
  const tempoAfter = tempoAt(song, at + (pushRight ? 0 : length));
  let tempo = song.tempoChanges
    .filter((change) => pushRight || change.bar < at || change.bar >= end)
    .map((change) => ({ ...change, bar: shift(change.bar) }));
  for (const change of content.tempo) tempo = withTempo(tempo, at + change.bar, change.bpm);
  tempo = withTempo(tempo, end, tempoAfter);
  const placed = content.clips.map((clip) => ({
    ...clip,
    id: makeId('clip'),
    startBar: clip.startBar + at,
  }));
  return { ...song, clips: byStart([...clips, ...placed]), sections, tempoChanges: tempo };
}

function withinLimits(song: Song, fallback: Song): Song {
  const tooLong = songLengthBars(song) > songLimits.maxBars;
  const tooManyTempos = song.tempoChanges.length > songLimits.maxTempoChanges;
  return tooLong || tooManyTempos ? fallback : song;
}

function findSection(song: Song, id: string): Section | undefined {
  return song.sections.find((section) => section.id === id);
}

/** Moves the section with its clips and tempo changes; it covers what is at the target. */
export function moveSection(song: Song, id: string, startBar: number): Song {
  const section = findSection(song, id);
  if (section === undefined) return song;
  const target = clamp(Math.round(startBar), 0, songLimits.maxBars - section.lengthBars);
  if (target === section.startBar) return song;
  const content = contentOf(song, section.startBar, endOf(section));
  const emptied = removeRange(song, section.startBar, endOf(section), false);
  const inserted = insertRange(emptied, target, section.lengthBars, content, false);
  return withinLimits(placeSection(inserted, { ...section, startBar: target }), song);
}

/** Copies the section with its content directly after itself and pushes the rest right. */
export function duplicateSection(song: Song, id: string): { song: Song; id: string | null } {
  const section = findSection(song, id);
  if (section === undefined) return { song, id: null };
  const end = endOf(section);
  const content = contentOf(song, section.startBar, end);
  const inserted = insertRange(song, end, section.lengthBars, content, true);
  const copy: Section = {
    ...section,
    id: makeId('section'),
    name: nextSectionName(song.sections, section.type),
    startBar: end,
  };
  const next = withinLimits(placeSection(inserted, copy), song);
  return next === song ? { song, id: null } : { song: next, id: copy.id };
}

/** Removes the section with its clips and tempo changes and closes the gap. */
export function removeSection(song: Song, id: string): Song {
  const section = findSection(song, id);
  if (section === undefined) return song;
  return removeRange(song, section.startBar, endOf(section), true);
}

// Tempo ---------------------------------------------------------------------------------------

export function tempoAt(song: Song, bar: number): number {
  return tempoIn(song.tempoChanges, bar);
}

/** Adds a tempo change, or changes the one at that bar. */
export function addTempoChange(song: Song, bar: number, bpm: number): Song {
  const at = Math.round(bar);
  if (at < 0 || at >= songLimits.maxBars) return song;
  const tempoChanges = normalizedTempo([...song.tempoChanges, { bar: at, bpm: clampTempo(bpm) }]);
  if (tempoChanges.length > songLimits.maxTempoChanges) return song;
  return { ...song, tempoChanges };
}

/** Changes the tempo change in force at the bar. */
export function setTempo(song: Song, bar: number, bpm: number): Song {
  const inForce = song.tempoChanges.filter((change) => change.bar <= bar).at(-1);
  if (inForce === undefined) return song;
  return addTempoChange(song, inForce.bar, bpm);
}

/** Moves a tempo change to another bar, replacing one there; the one at bar 1 stays. */
export function moveTempoChange(song: Song, fromBar: number, toBar: number): Song {
  const change = song.tempoChanges.find((candidate) => candidate.bar === fromBar);
  const target = clamp(Math.round(toBar), 1, songLimits.maxBars - 1);
  if (change === undefined || fromBar === 0 || target === fromBar) return song;
  const others = song.tempoChanges.filter((candidate) => candidate !== change);
  return { ...song, tempoChanges: normalizedTempo([...others, { ...change, bar: target }]) };
}

export function removeTempoChange(song: Song, bar: number): Song {
  if (bar === 0 || !song.tempoChanges.some((change) => change.bar === bar)) return song;
  return { ...song, tempoChanges: song.tempoChanges.filter((change) => change.bar !== bar) };
}

// Time signatures and positions ---------------------------------------------------------------

/** The time signature comes from the clips; a gap keeps the one before, 4/4 at the start. */
export function timeSignatureAt(song: Song, bar: number): TimeSignature {
  const clip = song.clips.filter((candidate) => candidate.startBar <= bar).at(-1);
  return clip?.groove.timeSignature ?? defaultTimeSignature;
}

export interface MeterSegment {
  bar: number;
  tick: number;
  timeSignature: TimeSignature;
}

/** Where each time signature starts, in bars and ticks. */
export function meterChanges(song: Song): MeterSegment[] {
  const segments: MeterSegment[] = [{ bar: 0, tick: 0, timeSignature: defaultTimeSignature }];
  for (const clip of song.clips) {
    const last = segments[segments.length - 1] ?? segments[0];
    if (last === undefined) break;
    if (sameTimeSignature(last.timeSignature, clip.groove.timeSignature)) continue;
    const tick = last.tick + (clip.startBar - last.bar) * ticksPerBar(last.timeSignature);
    const segment = { bar: clip.startBar, tick, timeSignature: clip.groove.timeSignature };
    if (clip.startBar === last.bar) segments[segments.length - 1] = segment;
    else segments.push(segment);
  }
  return segments;
}

/** The fractional bar at a song tick (as the playhead event reports ticks). */
export function barAtTick(song: Song, tick: number): number {
  const segment = meterChanges(song)
    .filter((candidate) => candidate.tick <= tick)
    .at(-1);
  if (segment === undefined) return 0;
  return segment.bar + (tick - segment.tick) / ticksPerBar(segment.timeSignature);
}

export function tickAtBar(song: Song, bar: number): number {
  const segment = meterChanges(song)
    .filter((candidate) => candidate.bar <= bar)
    .at(-1);
  if (segment === undefined) return 0;
  return segment.tick + (bar - segment.bar) * ticksPerBar(segment.timeSignature);
}

/** How long the song's clips take to play, in seconds. */
export function songDurationSeconds(song: Song): number {
  const length = songLengthBars(song);
  let seconds = 0;
  for (let bar = 0; bar < length; bar += 1) {
    const quarters = ticksPerBar(timeSignatureAt(song, bar)) / patternLimits.ticksPerQuarterNote;
    seconds += (quarters * 60) / tempoAt(song, bar);
  }
  return seconds;
}

// Loop range and the engine -------------------------------------------------------------------

/** Sets the loop range; an empty range clears it. */
export function setLoopRange(song: Song, range: BarRange | null): Song {
  if (range === null) return song.loopRange === null ? song : { ...song, loopRange: null };
  const startBar = clamp(Math.round(range.startBar), 0, songLimits.maxBars - 1);
  const endBar = clamp(Math.round(range.endBar), 0, songLimits.maxBars);
  return { ...song, loopRange: endBar > startBar ? { startBar, endBar } : null };
}

/** What the engine plays: the clips, the tempo map and the loop range. */
export function toEngineSong(song: Song): EngineSong {
  return {
    clips: song.clips.map((clip) => ({
      startBar: clip.startBar,
      lengthBars: clip.lengthBars,
      groove: clip.groove,
      fill: clip.fill,
      crashOnDownbeat: clip.crashOnDownbeat,
    })),
    tempoChanges: song.tempoChanges,
    loopRange: song.loopRange,
  };
}
