import { useState } from 'react';
import { removeGroove, renameGroove, togglePreview, loadLibraryGroove } from '../../bridge/engine';
import { libraryLimits, type LibraryGroove } from '../../bridge/messages';
import { Button } from '../../components/ui/Button';
import { cn } from '../../lib/cn';
import { useAppStore } from '../../store/appStore';
import { timeSignatureLabel } from './libraryModel';

type Mode = 'idle' | 'confirmUse' | 'renaming' | 'confirmRemove';

function details(groove: LibraryGroove): string {
  const bars = groove.bars === 1 ? '1 bar' : `${String(groove.bars)} bars`;
  return [
    groove.style,
    groove.part,
    `${String(Math.round(groove.bpm))} bpm`,
    timeSignatureLabel(groove.timeSignature),
    bars,
  ].join(' · ');
}

function RenameForm({ groove, onClose }: { groove: LibraryGroove; onClose: () => void }) {
  const [name, setName] = useState(groove.name);
  const trimmed = name.trim();

  return (
    <form
      aria-label={`Rename ${groove.name}`}
      className="flex flex-wrap items-center gap-2"
      onSubmit={(event) => {
        event.preventDefault();
        if (trimmed === '') return;
        onClose();
        void renameGroove(groove.id, trimmed);
      }}
    >
      <label className="flex items-center gap-2">
        Name
        <input
          value={name}
          maxLength={libraryLimits.maxNameLength}
          onChange={(event) => {
            setName(event.target.value);
          }}
          className="w-56 rounded-md bg-surface px-2 py-1"
        />
      </label>
      <Button type="submit" disabled={trimmed === ''}>
        Save
      </Button>
      <Button variant="secondary" onClick={onClose}>
        Cancel
      </Button>
    </form>
  );
}

export function GrooveRow({ groove }: { groove: LibraryGroove }) {
  const previewing = useAppStore((state) => state.previewId === groove.id);
  const edited = useAppStore((state) => state.patternEdited);
  const [mode, setMode] = useState<Mode>('idle');
  const close = () => {
    setMode('idle');
  };
  const load = () => {
    close();
    void loadLibraryGroove(groove.id);
  };

  return (
    <li
      className={cn(
        'flex flex-col gap-2 rounded-md px-3 py-2',
        previewing ? 'bg-accent/15' : 'hover:bg-surface/60',
      )}
    >
      <div className="flex flex-wrap items-center gap-3">
        <div className="flex min-w-48 flex-1 flex-col">
          <span className="font-medium">
            {groove.name}
            {groove.source === 'user' && (
              <span className="ml-2 text-xs text-ink-muted">My grooves</span>
            )}
          </span>
          <span className="text-xs text-ink-muted">{details(groove)}</span>
        </div>
        <Button
          variant="secondary"
          aria-pressed={previewing}
          aria-label={`Preview ${groove.name}`}
          onClick={() => {
            void togglePreview(groove.id);
          }}
        >
          {previewing ? 'Stop' : 'Preview'}
        </Button>
        <Button
          aria-label={`Use ${groove.name}`}
          onClick={() => {
            if (edited) setMode('confirmUse');
            else load();
          }}
        >
          Use
        </Button>
        {groove.source === 'user' && (
          <>
            <Button
              variant="secondary"
              aria-label={`Rename ${groove.name}`}
              onClick={() => {
                setMode('renaming');
              }}
            >
              Rename
            </Button>
            <Button
              variant="secondary"
              aria-label={`Remove ${groove.name}`}
              onClick={() => {
                setMode('confirmRemove');
              }}
            >
              Remove
            </Button>
          </>
        )}
      </div>

      {mode === 'confirmUse' && (
        <div
          role="group"
          aria-label="Unsaved changes"
          className="flex flex-wrap items-center gap-3 text-sm"
        >
          <span className="text-danger">Discard the unsaved changes and use {groove.name}?</span>
          <Button onClick={load}>Discard and use</Button>
          <Button variant="secondary" onClick={close}>
            Cancel
          </Button>
        </div>
      )}

      {mode === 'renaming' && <RenameForm groove={groove} onClose={close} />}

      {mode === 'confirmRemove' && (
        <div
          role="group"
          aria-label={`Remove ${groove.name}`}
          className="flex flex-wrap items-center gap-3 text-sm"
        >
          <span className="text-danger">
            Remove {groove.name} from My grooves and delete its file?
          </span>
          <Button
            onClick={() => {
              close();
              void removeGroove(groove.id);
            }}
          >
            Remove
          </Button>
          <Button variant="secondary" onClick={close}>
            Cancel
          </Button>
        </div>
      )}
    </li>
  );
}
