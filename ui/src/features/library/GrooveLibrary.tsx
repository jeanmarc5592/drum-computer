import { useEffect, useState } from 'react';
import { stopPreview } from '../../bridge/engine';
import { Button } from '../../components/ui/Button';
import { panelLabelClass } from '../../components/ui/styles';
import { useAppStore } from '../../store/appStore';
import { GrooveRow } from './GrooveRow';
import { ImportForm } from './ImportForm';
import { LibraryFilters } from './LibraryFilters';
import { filterGrooves } from './libraryModel';

function GrooveCredit() {
  return (
    <details className="shrink-0 border-t border-surface-raised px-4 py-3 text-[11px] text-ink-muted">
      <summary className="cursor-pointer rounded-sm hover:text-ink focus-visible:outline-2 focus-visible:outline-accent">
        About the grooves
      </summary>
      <p className="mt-2 leading-relaxed">
        The rock and punk grooves are cut from the Magenta Groove MIDI Dataset by Google LLC,
        licensed under CC BY 4.0 (Gillick et al., “Learning to Groove with Inverse Sequence
        Transformations”, ICML 2019). The metal grooves are written for Drum Computer.
      </p>
    </details>
  );
}

export function GrooveLibrary() {
  const grooves = useAppStore((state) => state.libraryGrooves);
  const problems = useAppStore((state) => state.libraryProblems);
  const filter = useAppStore((state) => state.libraryFilter);
  const previewId = useAppStore((state) => state.previewId);
  const notice = useAppStore((state) => state.libraryNotice);
  const importErrors = useAppStore((state) => state.importErrors);
  const actionError = useAppStore((state) => state.libraryActionError);
  const [importing, setImporting] = useState(false);
  const shown = filterGrooves(grooves, filter);

  // Escape ends a preview from anywhere in the app.
  useEffect(() => {
    if (previewId === '') return;
    const onKeyDown = (event: KeyboardEvent) => {
      if (event.key === 'Escape') void stopPreview();
    };
    window.addEventListener('keydown', onKeyDown);
    return () => {
      window.removeEventListener('keydown', onKeyDown);
    };
  }, [previewId]);

  return (
    <section aria-labelledby="library-heading" className="flex min-h-0 flex-1 flex-col">
      <div className="flex shrink-0 items-center justify-between gap-2 px-4 pt-3.5 pb-2">
        <h2 id="library-heading" className={panelLabelClass}>
          Groove library
        </h2>
        <Button
          className="h-[26px] px-2 text-[11px]"
          onClick={() => {
            setImporting(true);
          }}
        >
          Import MIDI…
        </Button>
      </div>

      <div className="flex shrink-0 flex-col gap-2.5 px-4 pb-3">
        {importing && (
          <ImportForm
            onClose={() => {
              setImporting(false);
            }}
          />
        )}

        {notice !== null && <p className="text-xs">{notice}</p>}
        {importErrors.length > 0 && (
          <ul aria-label="Files not imported" className="flex flex-col gap-1 text-xs text-danger">
            {importErrors.map((error, index) => (
              // Messages may repeat, and the list only changes as a whole.
              <li key={`${String(index)}:${error}`}>{error}</li>
            ))}
          </ul>
        )}
        {actionError !== null && (
          <p role="alert" className="text-xs text-danger">
            {actionError}
          </p>
        )}
        {problems.length > 0 && (
          <details className="text-xs text-danger">
            <summary className="cursor-pointer">
              {problems.length === 1
                ? '1 problem with the library'
                : `${String(problems.length)} problems with the library`}
            </summary>
            <ul className="mt-2 flex flex-col gap-1 font-mono text-[11px]">
              {problems.map((problem, index) => (
                <li key={`${String(index)}:${problem}`}>{problem}</li>
              ))}
            </ul>
          </details>
        )}

        <LibraryFilters />

        <p className="text-[11px] text-ink-faint" aria-live="polite">
          {shown.length === 1 ? '1 groove' : `${String(shown.length)} grooves`}
          {previewId !== '' && ' · Previewing, Escape stops'}
        </p>
      </div>

      {shown.length > 0 ? (
        <ul
          aria-label="Grooves"
          className="min-h-0 flex-1 overflow-y-auto border-t border-surface-raised"
        >
          {shown.map((groove) => (
            <GrooveRow key={groove.id} groove={groove} />
          ))}
        </ul>
      ) : (
        <p className="flex-1 px-4 text-ink-muted">
          {grooves.length === 0 ? 'The library is empty.' : 'No groove matches the filters.'}
        </p>
      )}

      <GrooveCredit />
    </section>
  );
}
