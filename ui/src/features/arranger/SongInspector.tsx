import type { ReactNode } from 'react';
import { editSong } from '../../bridge/engine';
import { songLimits, transportLimits } from '../../bridge/messages';
import { Button } from '../../components/ui/Button';
import { fieldClass, panelLabelClass } from '../../components/ui/styles';
import { useAppStore } from '../../store/appStore';
import { barCount } from '../editor/gridModel';
import { ClipNameField } from './ClipNameField';
import { NumberField } from './NumberField';
import {
  maxSectionNameLength,
  moveClip,
  moveSection,
  moveTempoChange,
  removeTempoChange,
  renameSection,
  resizeClip,
  sectionAt,
  sectionLabels,
  setClipCrash,
  setTempo,
  tempoAt,
  type Clip,
  type Section,
  type Song,
} from './songModel';

interface SongInspectorProps {
  onOpenClip: (id: string) => void;
  /** The fill picker, once the arranger can read library grooves. */
  fillPicker?: ((clip: Clip) => ReactNode) | undefined;
}

function Field({ label, children }: { label: string; children: ReactNode }) {
  return (
    <label className="flex flex-col gap-1">
      <span className="text-[11px] text-ink-muted">{label}</span>
      {children}
    </label>
  );
}

function ClipDetails({
  song,
  clip,
  onOpenClip,
  fillPicker,
}: {
  song: Song;
  clip: Clip;
  onOpenClip: (id: string) => void;
  fillPicker?: ((clip: Clip) => ReactNode) | undefined;
}) {
  const grooveBars = barCount(clip.groove);
  const origin = clip.origin === undefined ? [] : [clip.origin.style, clip.origin.part];
  const twins = song.clips.filter(
    (other) => other.id !== clip.id && other.groove.name === clip.groove.name,
  );
  return (
    <>
      <div className="w-56 shrink-0">
        <div className={panelLabelClass}>Selected</div>
        <h2 className="mt-1.5 truncate text-lg font-semibold">{clip.groove.name}</h2>
        <p className="mt-1 text-ink-muted">
          {[...origin, `${String(grooveBars)}-bar loop`].join(' · ')}
        </p>
        <div className="mt-3.5 flex gap-2">
          <Button
            onClick={() => {
              onOpenClip(clip.id);
            }}
          >
            Open in editor
          </Button>
        </div>
        <p className="mt-3 text-[11px] leading-snug text-ink-faint">
          Each clip is its own copy: edits change only this clip
          {twins[0] === undefined
            ? '.'
            : `, not the other “${clip.groove.name}” at bar ${String(twins[0].startBar + 1)}.`}
        </p>
      </div>
      <div className="grid flex-1 grid-cols-3 content-start gap-x-7 gap-y-4">
        <Field label="Name">
          <ClipNameField clipId={clip.id} name={clip.groove.name} />
        </Field>
        <Field label="Length (bars)">
          <NumberField
            label="Length in bars"
            value={clip.lengthBars}
            min={1}
            max={songLimits.maxClipBars}
            onCommit={(bars) => {
              editSong((next) => resizeClip(next, clip.id, bars));
            }}
          />
        </Field>
        <Field label="Section">
          <span className="text-[16px] text-ink">
            {sectionAt(song, clip.startBar)?.name ?? '—'}
          </span>
        </Field>
        <Field label="Fill at the end">
          {fillPicker?.(clip) ?? (
            <span className="text-[16px] text-ink">{clip.fill?.name ?? 'None'}</span>
          )}
        </Field>
        <Field label="Tempo">
          <span className="font-mono text-[16px] text-ink">
            {`${String(tempoAt(song, clip.startBar))} bpm (song)`}
          </span>
        </Field>
        <Field label="Starts at bar">
          <NumberField
            label="Starts at bar"
            value={clip.startBar + 1}
            min={1}
            max={songLimits.maxBars - clip.lengthBars + 1}
            onCommit={(bar) => {
              editSong((next) => moveClip(next, clip.id, bar - 1));
            }}
          />
        </Field>
        <label className="flex items-center gap-2 self-end pb-1.5">
          <input
            type="checkbox"
            checked={clip.crashOnDownbeat}
            onChange={(event) => {
              const on = event.target.checked;
              editSong((next) => setClipCrash(next, clip.id, on));
            }}
            className="size-4 accent-accent"
          />
          <span>Crash on the downbeat</span>
        </label>
      </div>
    </>
  );
}

function SectionDetails({ section }: { section: Section }) {
  return (
    <>
      <div className="w-56 shrink-0">
        <div className={panelLabelClass}>Selected section</div>
        <h2 className="mt-1.5 truncate text-lg font-semibold">{section.name}</h2>
        <p className="mt-1 text-ink-muted">
          {`${sectionLabels[section.type]} · ${String(section.lengthBars)} bars`}
        </p>
      </div>
      <div className="grid flex-1 grid-cols-3 content-start gap-x-7 gap-y-4">
        <Field label="Name">
          <input
            key={section.name}
            defaultValue={section.name}
            maxLength={maxSectionNameLength}
            aria-label="Section name"
            onBlur={(event) => {
              const name = event.target.value;
              editSong((next) => renameSection(next, section.id, name));
            }}
            onKeyDown={(event) => {
              if (event.key === 'Enter') event.currentTarget.blur();
            }}
            className={fieldClass}
          />
        </Field>
        <Field label="Starts at bar">
          <NumberField
            label="Section starts at bar"
            value={section.startBar + 1}
            min={1}
            max={songLimits.maxBars - section.lengthBars + 1}
            onCommit={(bar) => {
              editSong((next) => moveSection(next, section.id, bar - 1));
            }}
          />
        </Field>
      </div>
    </>
  );
}

function TempoDetails({ song, bar }: { song: Song; bar: number }) {
  const bpm = tempoAt(song, bar);
  return (
    <>
      <div className="w-56 shrink-0">
        <div className={panelLabelClass}>Selected tempo change</div>
        <h2 className="mt-1.5 font-mono text-lg font-semibold">{`${String(bpm)} BPM`}</h2>
        <p className="mt-1 text-ink-muted">{`From bar ${String(bar + 1)}`}</p>
      </div>
      <div className="grid flex-1 grid-cols-3 content-start gap-x-7 gap-y-4">
        <Field label="Tempo (BPM)">
          <NumberField
            label="Tempo in BPM"
            value={bpm}
            min={transportLimits.minBpm}
            max={transportLimits.maxBpm}
            step={0.1}
            onCommit={(value) => {
              editSong((next) => setTempo(next, bar, value));
            }}
          />
        </Field>
        {bar > 0 && (
          <Field label="At bar">
            <NumberField
              label="Tempo change at bar"
              value={bar + 1}
              min={2}
              max={songLimits.maxBars}
              onCommit={(target) => {
                editSong((next) => moveTempoChange(next, bar, target - 1));
                useAppStore.getState().songSelectionChanged({ kind: 'tempo', bar: target - 1 });
              }}
            />
          </Field>
        )}
        {bar > 0 && (
          <div className="self-end">
            <Button
              onClick={() => {
                editSong((next) => removeTempoChange(next, bar));
                useAppStore.getState().songSelectionChanged(null);
              }}
            >
              Remove tempo change
            </Button>
          </div>
        )}
      </div>
    </>
  );
}

/** Every setting of the selected clip, section or tempo change, as plain form controls. */
export function SongInspector({ onOpenClip, fillPicker }: SongInspectorProps) {
  const song = useAppStore((state) => state.song);
  const selection = useAppStore((state) => state.songSelection);

  let content: ReactNode = (
    <p className="text-ink-muted">
      Select a clip, a section or a tempo change to see its settings. Click the bar ruler to set the
      playhead, drag in it to set the loop range.
    </p>
  );
  if (selection?.kind === 'clips') {
    const clip = song.clips.find((candidate) => candidate.id === selection.ids.at(-1));
    if (clip !== undefined)
      content =
        selection.ids.length > 1 ? (
          <p className="text-ink-muted">{`${String(selection.ids.length)} clips selected.`}</p>
        ) : (
          <ClipDetails song={song} clip={clip} onOpenClip={onOpenClip} fillPicker={fillPicker} />
        );
  } else if (selection?.kind === 'section') {
    const section = song.sections.find((candidate) => candidate.id === selection.id);
    if (section !== undefined) content = <SectionDetails section={section} />;
  } else if (selection?.kind === 'tempo') {
    content = <TempoDetails song={song} bar={selection.bar} />;
  }

  return (
    <section
      aria-label="Inspector"
      className="m-5 mt-6 flex gap-7 rounded-lg border border-line bg-panel px-5 py-4.5"
    >
      {content}
    </section>
  );
}
