import { useState } from 'react';
import { chooseGroove, saveGroove } from '../../bridge/engine';
import type { GrooveState, Pattern } from '../../bridge/messages';
import { Button } from '../../components/ui/Button';
import { useAppStore } from '../../store/appStore';
import { barCount } from '../editor/gridModel';
import { gmPads } from '../kit/gmPads';

function noteLabel(note: number): string {
  const pad = gmPads.find((candidate) => candidate.note === note);
  return pad === undefined ? String(note) : `${String(note)} (${pad.name})`;
}

function barsLabel(bars: number): string {
  return bars === 1 ? '1 bar' : `${String(bars)} bars`;
}

function GrooveStatus({
  groove,
  pattern,
  edited,
}: {
  groove: GrooveState;
  pattern: Pattern | null;
  edited: boolean;
}) {
  if (groove.status === 'error') {
    return (
      <p role="alert" className="text-danger">
        Could not load {groove.name}: {groove.error}
      </p>
    );
  }

  // The editor's pattern is what plays, also before it was ever saved.
  if (pattern === null) return <p className="text-ink-muted">No groove loaded</p>;

  return (
    <p className="flex flex-wrap gap-3">
      <span className="font-medium">{pattern.name}</span>
      <span className="text-ink-muted">{barsLabel(barCount(pattern))}</span>
      {edited && <span className="text-accent">Unsaved changes</span>}
    </p>
  );
}

export function GroovePanel() {
  const groove = useAppStore((state) => state.groove);
  const pattern = useAppStore((state) => state.pattern);
  const edited = useAppStore((state) => state.patternEdited);
  const actionError = useAppStore((state) => state.grooveActionError);
  const kitName = useAppStore((state) => state.kit.kitName);
  const availableNotes = useAppStore((state) => state.kit.availableNotes);
  const [confirmingLoad, setConfirmingLoad] = useState(false);

  // Computed here, so the list follows kit changes and edits (docs/PLAN_M2.md).
  const notes = [...new Set((pattern?.hits ?? []).map((hit) => hit.note))].sort((a, b) => a - b);
  const missingNotes =
    availableNotes.length > 0 ? notes.filter((note) => !availableNotes.includes(note)) : [];

  const choose = () => {
    setConfirmingLoad(false);
    void chooseGroove();
  };

  return (
    <section
      aria-labelledby="groove-heading"
      className="flex flex-col gap-4 rounded-lg bg-surface-raised p-6"
    >
      <h2 id="groove-heading" className="text-lg font-semibold">
        Groove
      </h2>

      <GrooveStatus groove={groove} pattern={pattern} edited={edited} />

      {missingNotes.length > 0 && (
        <p className="text-sm text-ink-muted">
          No sound in {kitName} for {missingNotes.length === 1 ? 'note' : 'notes'}{' '}
          {missingNotes.map(noteLabel).join(', ')}
        </p>
      )}

      {groove.warnings.length > 0 && (
        <details className="text-sm text-ink-muted">
          <summary className="cursor-pointer">
            {groove.warnings.length === 1
              ? '1 warning'
              : `${String(groove.warnings.length)} warnings`}
          </summary>
          <ul className="mt-2 flex max-h-48 flex-col gap-1 overflow-y-auto font-mono text-xs">
            {groove.warnings.map((warning, index) => (
              // Warnings may repeat, and the list only changes as a whole.
              <li key={`${String(index)}:${warning}`}>{warning}</li>
            ))}
          </ul>
        </details>
      )}

      <div className="flex flex-wrap items-center gap-4">
        <Button
          onClick={() => {
            if (edited) setConfirmingLoad(true);
            else choose();
          }}
        >
          Choose groove…
        </Button>
        <Button
          variant="secondary"
          disabled={pattern === null}
          onClick={() => {
            void saveGroove();
          }}
        >
          Save as MIDI…
        </Button>
      </div>

      {confirmingLoad && (
        <div
          role="group"
          aria-label="Unsaved changes"
          className="flex flex-wrap items-center gap-3 text-sm"
        >
          <span className="text-danger">Discard the unsaved changes and load another groove?</span>
          <Button onClick={choose}>Discard and choose…</Button>
          <Button
            variant="secondary"
            onClick={() => {
              setConfirmingLoad(false);
            }}
          >
            Cancel
          </Button>
        </div>
      )}

      {actionError !== null && (
        <p role="alert" className="text-danger">
          {actionError}
        </p>
      )}
    </section>
  );
}
