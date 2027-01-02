import { useState } from 'react';
import {
  addLibraryGrooveToSong,
  removeGroove,
  renameGroove,
  togglePreview,
  loadLibraryGroove,
} from '../../bridge/engine';
import { libraryLimits, type LibraryGroove } from '../../bridge/messages';
import { Button } from '../../components/ui/Button';
import { SpeakerIcon } from '../../components/ui/SpeakerIcon';
import { fieldClass } from '../../components/ui/styles';
import { cn } from '../../lib/cn';
import { useAppStore } from '../../store/appStore';
import { startLibraryDrag } from './libraryDrag';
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
      className="flex flex-col gap-2"
      onSubmit={(event) => {
        event.preventDefault();
        if (trimmed === '') return;
        onClose();
        void renameGroove(groove.id, trimmed);
      }}
    >
      <label className="flex flex-col gap-1 text-[11px] text-ink-muted">
        Name
        <input
          value={name}
          maxLength={libraryLimits.maxNameLength}
          onChange={(event) => {
            setName(event.target.value);
          }}
          className={cn(fieldClass, 'w-full')}
        />
      </label>
      <div className="flex gap-2">
        <Button type="submit" variant="primary" disabled={trimmed === ''}>
          Save
        </Button>
        <Button onClick={onClose}>Cancel</Button>
      </div>
    </form>
  );
}

function Confirmation({
  label,
  question,
  confirm,
  onConfirm,
  onCancel,
}: {
  label: string;
  question: string;
  confirm: string;
  onConfirm: () => void;
  onCancel: () => void;
}) {
  return (
    <div role="group" aria-label={label} className="flex flex-col gap-2 text-xs">
      <span className="text-danger">{question}</span>
      <div className="flex gap-2">
        <Button variant="primary" onClick={onConfirm}>
          {confirm}
        </Button>
        <Button onClick={onCancel}>Cancel</Button>
      </div>
    </div>
  );
}

/** One groove in the sidebar: the speaker button previews it, Use loads it into the editor.
    In the arranger, Add puts it into the song, and the row can be dragged onto the Grooves lane. */
export function GrooveRow({ groove }: { groove: LibraryGroove }) {
  const previewing = useAppStore((state) => state.previewId === groove.id);
  const inArranger = useAppStore((state) => state.workTab === 'arranger');
  const edited = useAppStore((state) => state.patternEdited);
  const [mode, setMode] = useState<Mode>('idle');
  const close = () => {
    setMode('idle');
  };
  const load = () => {
    close();
    void loadLibraryGroove(groove.id);
  };
  const isUserGroove = groove.source === 'user';

  return (
    <li
      className={cn(
        'flex flex-col gap-2 border-b border-surface-raised px-4 py-[9px]',
        previewing ? 'bg-accent-bg' : 'hover:bg-panel',
      )}
    >
      <div className="flex items-center gap-2.5">
        <div
          className={cn('flex min-w-0 flex-1 flex-col', inArranger && 'cursor-grab select-none')}
          onPointerDown={(event) => {
            startLibraryDrag(event, groove);
          }}
        >
          <span className={cn('truncate', previewing ? 'text-led-soft' : 'text-ink')}>
            {groove.name}
            {isUserGroove && (
              <span className="ml-1.5 text-[10px] tracking-[0.1em] text-ink-faint uppercase">
                My grooves
              </span>
            )}
          </span>
          <span title={details(groove)} className="truncate text-[11px] text-ink-faint">
            {details(groove)}
          </span>
        </div>
        <button
          type="button"
          aria-pressed={previewing}
          aria-label={`Preview ${groove.name}`}
          onClick={() => {
            void togglePreview(groove.id);
          }}
          className={cn(
            'order-first grid size-5 shrink-0 place-items-center rounded-full focus-visible:outline-2 focus-visible:outline-accent',
            previewing ? 'text-accent' : 'text-ink-faint hover:text-ink',
          )}
        >
          <SpeakerIcon className={cn(previewing && 'drop-shadow-[0_0_4px_var(--color-accent)]')} />
          <span className="sr-only">{previewing ? 'Stop' : 'Preview'}</span>
        </button>
        {inArranger ? (
          <Button
            aria-label={`Add ${groove.name} to the song`}
            className="h-6 px-2 text-[11px]"
            onClick={() => {
              void addLibraryGrooveToSong(groove.id);
            }}
          >
            Add to song
          </Button>
        ) : (
          <Button
            aria-label={`Use ${groove.name}`}
            className="h-6 px-2 text-[11px]"
            onClick={() => {
              if (edited) setMode('confirmUse');
              else load();
            }}
          >
            Use
          </Button>
        )}
      </div>

      {isUserGroove && mode === 'idle' && (
        <div className="flex gap-3 pl-[30px] text-[11px]">
          <Button
            variant="ghost"
            aria-label={`Rename ${groove.name}`}
            className="text-[11px]"
            onClick={() => {
              setMode('renaming');
            }}
          >
            Rename
          </Button>
          <Button
            variant="ghost"
            aria-label={`Remove ${groove.name}`}
            className="text-[11px]"
            onClick={() => {
              setMode('confirmRemove');
            }}
          >
            Remove
          </Button>
        </div>
      )}

      {mode === 'confirmUse' && (
        <Confirmation
          label="Unsaved changes"
          question={`Discard the unsaved changes and use ${groove.name}?`}
          confirm="Discard and use"
          onConfirm={load}
          onCancel={close}
        />
      )}

      {mode === 'renaming' && <RenameForm groove={groove} onClose={close} />}

      {mode === 'confirmRemove' && (
        <Confirmation
          label={`Remove ${groove.name}`}
          question={`Remove ${groove.name} from My grooves and delete its file?`}
          confirm="Remove"
          onConfirm={() => {
            close();
            void removeGroove(groove.id);
          }}
          onCancel={close}
        />
      )}
    </li>
  );
}
