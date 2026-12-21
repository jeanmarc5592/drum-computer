import { chooseKit, openAudioSettings } from '../../bridge/engine';
import type { KitState } from '../../bridge/messages';
import { Button } from '../../components/ui/Button';
import { useAppStore } from '../../store/appStore';

function KitStatus({ kit }: { kit: KitState }) {
  switch (kit.status) {
    case 'idle':
      return <p className="text-ink-muted">No kit loaded</p>;

    case 'loading': {
      const percent = Math.round(kit.progress * 100);
      const label = `Loading ${kit.kitName}…`;
      return (
        <div className="flex flex-col gap-2">
          <p className="text-ink-muted">
            {label} {percent} %
          </p>
          <div
            role="progressbar"
            aria-label={label}
            aria-valuemin={0}
            aria-valuemax={100}
            aria-valuenow={percent}
            className="h-2 overflow-hidden rounded-full bg-surface"
          >
            <div className="h-full bg-accent" style={{ width: `${String(percent)}%` }} />
          </div>
        </div>
      );
    }

    case 'ready':
      return <p className="font-medium">{kit.kitName}</p>;

    case 'error':
      return (
        <p role="alert" className="text-danger">
          Could not load {kit.kitName}: {kit.error}
        </p>
      );
  }
}

export function KitPanel() {
  const kit = useAppStore((state) => state.kit);
  const actionError = useAppStore((state) => state.kitActionError);

  return (
    <section
      aria-labelledby="kit-heading"
      className="flex flex-col gap-4 rounded-lg bg-surface-raised p-6"
    >
      <h2 id="kit-heading" className="text-lg font-semibold">
        Kit
      </h2>

      <KitStatus kit={kit} />

      {kit.warnings.length > 0 && (
        <details className="text-sm text-ink-muted">
          <summary className="cursor-pointer">
            {kit.warnings.length === 1 ? '1 warning' : `${String(kit.warnings.length)} warnings`}
          </summary>
          <ul className="mt-2 flex max-h-48 flex-col gap-1 overflow-y-auto font-mono text-xs">
            {kit.warnings.map((warning, index) => (
              // Warnings may repeat, and the list only changes as a whole.
              <li key={`${String(index)}:${warning}`}>{warning}</li>
            ))}
          </ul>
        </details>
      )}

      <div className="flex items-center gap-4">
        <Button
          onClick={() => {
            void chooseKit();
          }}
        >
          Choose kit…
        </Button>
        <Button
          variant="secondary"
          onClick={() => {
            void openAudioSettings();
          }}
        >
          Audio settings…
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
