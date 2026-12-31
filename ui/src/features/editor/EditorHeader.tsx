import { useState } from 'react';
import {
  addPatternToSong,
  backToArranger,
  chooseGroove,
  editPattern,
  redoPattern,
  saveGroove,
  undoPattern,
} from '../../bridge/engine';
import { patternLimits } from '../../bridge/messages';
import { Button } from '../../components/ui/Button';
import { fieldClass } from '../../components/ui/styles';
import { cn } from '../../lib/cn';
import { useAppStore } from '../../store/appStore';
import { ClipNameField } from '../arranger/ClipNameField';
import { gmPads, type GmPad } from '../kit/gmPads';
import { padDisplayName } from '../kit/padNames';
import { barCount, resizePattern, resolutions } from './gridModel';
import { NewPatternForm } from './NewPatternForm';

const lengthChoices = Array.from({ length: patternLimits.maxBars }, (_, index) => index + 1);

function noteLabel(note: number, padName: (pad: GmPad) => string): string {
  const pad = gmPads.find((candidate) => candidate.note === note);
  return pad === undefined ? String(note) : `${String(note)} (${padName(pad)})`;
}

function barsLabel(bars: number): string {
  return bars === 1 ? '1 bar' : `${String(bars)} bars`;
}

/** The editor's header: the pattern's name and unsaved marker with Open MIDI…, New pattern…,
    Save as MIDI… and Export…; below it the grid resolution, the length (in bars), Undo, Redo and
    Add to song, and any messages about the groove (docs/PLAN_DESIGN.md). */
export function EditorHeader() {
  const groove = useAppStore((state) => state.groove);
  const pattern = useAppStore((state) => state.pattern);
  const padNames = useAppStore((state) => state.padNames);
  const padSamples = useAppStore((state) => state.kit.padSamples);
  const edited = useAppStore((state) => state.patternEdited);
  const actionError = useAppStore((state) => state.grooveActionError);
  const kitName = useAppStore((state) => state.kit.kitName);
  const availableNotes = useAppStore((state) => state.kit.availableNotes);
  const resolutionTicks = useAppStore((state) => state.resolutionTicks);
  const resolutionChanged = useAppStore((state) => state.resolutionChanged);
  const canUndo = useAppStore((state) => state.undoStack.length > 0);
  const canRedo = useAppStore((state) => state.redoStack.length > 0);
  const openClip = useAppStore((state) =>
    state.song.clips.find((clip) => clip.id === state.openClipId),
  );
  const [confirmingOpen, setConfirmingOpen] = useState(false);
  const [creating, setCreating] = useState(false);

  // Computed here, so the list follows kit changes and edits (docs/PLAN_M2.md).
  const notes = [...new Set((pattern?.hits ?? []).map((hit) => hit.note))].sort((a, b) => a - b);
  const missingNotes =
    availableNotes.length > 0 ? notes.filter((note) => !availableNotes.includes(note)) : [];

  const open = () => {
    setConfirmingOpen(false);
    void chooseGroove();
  };

  const hasMessages =
    groove.status === 'error' ||
    missingNotes.length > 0 ||
    groove.warnings.length > 0 ||
    confirmingOpen ||
    creating ||
    actionError !== null;

  return (
    <div className="shrink-0">
      {/* The buttons go to a second line when a clip's name and place leave them no room. */}
      <div className="flex min-h-[52px] flex-wrap items-center gap-x-3 gap-y-2 border-b border-line px-5 py-2.5">
        <div
          className={cn(
            'flex min-w-0 flex-1 items-center gap-3',
            openClip === undefined ? 'basis-60' : 'basis-auto',
          )}
        >
          {/* The editor's pattern is what plays, also before it was ever saved. */}
          {openClip === undefined ? (
            <h2 className="min-w-0 truncate font-semibold">
              {pattern?.name ?? 'No groove loaded'}
            </h2>
          ) : (
            <ClipNameField
              clipId={openClip.id}
              name={pattern?.name ?? openClip.groove.name}
              className="w-56 font-semibold"
            />
          )}
          {openClip === undefined ? (
            edited && <span className="shrink-0 text-xs text-accent-soft">Unsaved changes</span>
          ) : (
            <span className="shrink-0 text-xs text-ink-muted">
              {`Clip at bar ${String(openClip.startBar + 1)} · ${String(openClip.lengthBars)} bars · only this clip`}
            </span>
          )}
          {openClip !== undefined && (
            <Button
              variant="ghost"
              className="shrink-0 text-xs underline-offset-2 hover:underline"
              onClick={() => {
                void backToArranger();
              }}
            >
              Back to arranger
            </Button>
          )}
        </div>
        <div className="flex shrink-0 items-center gap-3">
          <Button
            onClick={() => {
              if (edited) setConfirmingOpen(true);
              else open();
            }}
          >
            Open MIDI…
          </Button>
          <Button
            onClick={() => {
              setCreating(true);
            }}
          >
            New pattern…
          </Button>
          <Button
            disabled={pattern === null}
            onClick={() => {
              void saveGroove();
            }}
          >
            Save as MIDI…
          </Button>
          <Button
            disabled={pattern === null}
            onClick={() => {
              useAppStore.getState().exportDialogOpened('pattern');
            }}
          >
            Export…
          </Button>
        </div>
      </div>

      <div className="flex items-center gap-4 border-b border-line bg-panel px-5 py-2.5 text-ink-muted">
        <label className="flex items-center gap-2">
          Grid
          <select
            value={resolutionTicks}
            onChange={(event) => {
              resolutionChanged(Number(event.target.value));
            }}
            className={`${fieldClass} font-mono`}
          >
            {resolutions.map((resolution) => (
              <option key={resolution.ticks} value={resolution.ticks}>
                {resolution.label}
              </option>
            ))}
          </select>
        </label>

        {pattern !== null && (
          <label className="flex items-center gap-2">
            Length
            <select
              value={barCount(pattern)}
              onChange={(event) => {
                const bars = Number(event.target.value);
                editPattern((current) => resizePattern(current, bars));
              }}
              className={`${fieldClass} font-mono`}
            >
              {lengthChoices.map((value) => (
                <option key={value} value={value}>
                  {barsLabel(value)}
                </option>
              ))}
            </select>
          </label>
        )}

        <div className="flex-1" />
        <Button disabled={!canUndo} onClick={undoPattern}>
          Undo
        </Button>
        <Button disabled={!canRedo} onClick={redoPattern}>
          Redo
        </Button>
        {/* A clip is already in the song. */}
        {openClip === undefined && (
          <Button
            disabled={pattern === null}
            onClick={() => {
              void addPatternToSong();
            }}
          >
            Add to song
          </Button>
        )}
      </div>

      {hasMessages && (
        <div className="flex flex-col gap-2 border-b border-line px-5 py-2.5 text-xs">
          {groove.status === 'error' && (
            <p role="alert" className="text-danger">
              Could not load {groove.name}: {groove.error}
            </p>
          )}

          {missingNotes.length > 0 && (
            <p className="text-ink-muted">
              No sound in {kitName} for {missingNotes.length === 1 ? 'note' : 'notes'}{' '}
              {missingNotes
                .map((note) => noteLabel(note, (pad) => padDisplayName(pad, padNames, padSamples)))
                .join(', ')}
            </p>
          )}

          {groove.warnings.length > 0 && (
            <details className="text-ink-muted">
              <summary className="cursor-pointer">
                {groove.warnings.length === 1
                  ? '1 warning'
                  : `${String(groove.warnings.length)} warnings`}
              </summary>
              <ul className="mt-2 flex max-h-48 flex-col gap-1 overflow-y-auto font-mono text-[11px]">
                {groove.warnings.map((warning, index) => (
                  // Warnings may repeat, and the list only changes as a whole.
                  <li key={`${String(index)}:${warning}`}>{warning}</li>
                ))}
              </ul>
            </details>
          )}

          {confirmingOpen && (
            <div
              role="group"
              aria-label="Unsaved changes"
              className="flex flex-wrap items-center gap-3"
            >
              <span className="text-danger">
                Discard the unsaved changes and open another groove?
              </span>
              <Button variant="primary" onClick={open}>
                Discard and open…
              </Button>
              <Button
                onClick={() => {
                  setConfirmingOpen(false);
                }}
              >
                Cancel
              </Button>
            </div>
          )}

          {creating && (
            <NewPatternForm
              onClose={() => {
                setCreating(false);
              }}
            />
          )}

          {actionError !== null && (
            <p role="alert" className="text-danger">
              {actionError}
            </p>
          )}
        </div>
      )}
    </div>
  );
}
