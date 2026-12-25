import { findMissingKit } from '../../bridge/engine';
import { Button } from '../../components/ui/Button';
import { useAppStore } from '../../store/appStore';

/** Above the work area: the kit the opened project names but that was not found, with
    "Find kit…", and a part of the project the UI could not read. */
export function ProjectNotice() {
  const missingKit = useAppStore((state) => state.missingKit);
  const projectError = useAppStore((state) => state.projectError);
  const dismissKit = useAppStore((state) => state.missingKitChanged);
  const dismissError = useAppStore((state) => state.projectErrorChanged);

  if (missingKit === null && projectError === null) return null;

  return (
    <div className="flex shrink-0 flex-col gap-2 border-b border-line bg-accent-bg px-5 py-2.5">
      {missingKit !== null && (
        <div role="alert" className="flex items-center gap-3">
          <span className="min-w-0 flex-1 truncate text-ink-soft" title={missingKit}>
            The project&apos;s kit was not found: {missingKit}
          </span>
          <Button
            variant="primary"
            onClick={() => {
              void findMissingKit();
            }}
          >
            Find kit…
          </Button>
          <Button
            onClick={() => {
              dismissKit(null);
            }}
          >
            Dismiss
          </Button>
        </div>
      )}
      {projectError !== null && (
        <div role="alert" className="flex items-center gap-3">
          <span className="min-w-0 flex-1 text-ink-soft">{projectError}</span>
          <Button
            onClick={() => {
              dismissError(null);
            }}
          >
            Dismiss
          </Button>
        </div>
      )}
    </div>
  );
}
