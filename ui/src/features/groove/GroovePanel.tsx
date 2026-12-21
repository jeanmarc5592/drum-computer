import { chooseGroove } from '../../bridge/engine';
import type { GrooveState } from '../../bridge/messages';
import { Button } from '../../components/ui/Button';
import { useAppStore } from '../../store/appStore';
import { gmPads } from '../kit/gmPads';

function noteLabel(note: number): string {
  const pad = gmPads.find((candidate) => candidate.note === note);
  return pad === undefined ? String(note) : `${String(note)} (${pad.name})`;
}

function GrooveStatus({ groove }: { groove: GrooveState }) {
  switch (groove.status) {
    case 'idle':
      return <p className="text-ink-muted">No groove loaded</p>;

    case 'ready':
      return (
        <p className="flex gap-3">
          <span className="font-medium">{groove.name}</span>
          <span className="text-ink-muted">
            {groove.bars === 1 ? '1 bar' : `${String(groove.bars)} bars`}
          </span>
        </p>
      );

    case 'error':
      return (
        <p role="alert" className="text-danger">
          Could not load {groove.name}: {groove.error}
        </p>
      );
  }
}

export function GroovePanel() {
  const groove = useAppStore((state) => state.groove);
  const actionError = useAppStore((state) => state.grooveActionError);
  const kitName = useAppStore((state) => state.kit.kitName);
  const availableNotes = useAppStore((state) => state.kit.availableNotes);

  // Computed here, so the list follows kit changes (docs/PLAN_M2.md).
  const missingNotes =
    availableNotes.length > 0 ? groove.notes.filter((note) => !availableNotes.includes(note)) : [];

  return (
    <section
      aria-labelledby="groove-heading"
      className="flex flex-col gap-4 rounded-lg bg-surface-raised p-6"
    >
      <h2 id="groove-heading" className="text-lg font-semibold">
        Groove
      </h2>

      <GrooveStatus groove={groove} />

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

      <div>
        <Button
          onClick={() => {
            void chooseGroove();
          }}
        >
          Choose groove…
        </Button>
      </div>

      {actionError !== null && (
        <p role="alert" className="text-danger">
          {actionError}
        </p>
      )}
    </section>
  );
}
