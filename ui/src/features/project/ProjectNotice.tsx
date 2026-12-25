import { choosePadSample, clearPadSample, findMissingKit } from '../../bridge/engine';
import { Button } from '../../components/ui/Button';
import { useAppStore } from '../../store/appStore';
import { gmPads } from '../kit/gmPads';

function padName(note: number): string {
  return gmPads.find((pad) => pad.note === note)?.name ?? `Note ${String(note)}`;
}

/** Above the work area: the kit the opened project names but that was not found, with
    "Find kit…", the pad samples that were not found (docs/PLAN_M7.md), and a part of the project
    the UI could not read. */
export function ProjectNotice() {
  const missingKit = useAppStore((state) => state.missingKit);
  const projectError = useAppStore((state) => state.projectError);
  const dismissKit = useAppStore((state) => state.missingKitChanged);
  const dismissError = useAppStore((state) => state.projectErrorChanged);
  const padSamples = useAppStore((state) => state.kit.padSamples);
  const missingSamples = padSamples.filter((sample) => sample.status === 'missing');

  if (missingKit === null && projectError === null && missingSamples.length === 0) return null;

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
      {missingSamples.map((sample) => (
        <div key={sample.note} role="alert" className="flex items-center gap-3">
          <span className="min-w-0 flex-1 truncate text-ink-soft" title={sample.path}>
            The sample for {padName(sample.note)} was not found: {sample.path}
          </span>
          <Button
            variant="primary"
            onClick={() => {
              void choosePadSample(sample.note);
            }}
          >
            Find sample…
          </Button>
          <Button
            onClick={() => {
              void clearPadSample(sample.note);
            }}
          >
            Back to kit sound
          </Button>
        </div>
      ))}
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
