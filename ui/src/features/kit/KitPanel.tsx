import { chooseKit, openAudioSettings } from '../../bridge/engine';
import type { KitState } from '../../bridge/messages';
import { Button } from '../../components/ui/Button';
import { panelLabelClass } from '../../components/ui/styles';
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
          <p className="truncate text-ink-muted">
            {label} {percent} %
          </p>
          <div
            role="progressbar"
            aria-label={label}
            aria-valuemin={0}
            aria-valuemax={100}
            aria-valuenow={percent}
            className="h-1.5 overflow-hidden rounded-full bg-well"
          >
            <div className="h-full bg-accent" style={{ width: `${String(percent)}%` }} />
          </div>
        </div>
      );
    }

    case 'ready':
      return <p className="truncate font-semibold">{kit.kitName}</p>;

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
    <section aria-labelledby="kit-heading" className="flex flex-col gap-2.5">
      <h2 id="kit-heading" className={panelLabelClass}>
        Kit
      </h2>

      <KitStatus kit={kit} />

      {kit.warnings.length > 0 && (
        <details className="text-xs text-ink-muted">
          <summary className="cursor-pointer">
            {kit.warnings.length === 1 ? '1 warning' : `${String(kit.warnings.length)} warnings`}
          </summary>
          <ul className="mt-2 flex max-h-48 flex-col gap-1 overflow-y-auto font-mono text-[11px]">
            {kit.warnings.map((warning, index) => (
              // Warnings may repeat, and the list only changes as a whole.
              <li key={`${String(index)}:${warning}`}>{warning}</li>
            ))}
          </ul>
        </details>
      )}

      <div className="flex gap-2">
        <Button
          onClick={() => {
            void chooseKit();
          }}
        >
          Load kit…
        </Button>
        <Button
          onClick={() => {
            void openAudioSettings();
          }}
        >
          Audio settings…
        </Button>
      </div>

      {actionError !== null && (
        <p role="alert" className="text-xs text-danger">
          {actionError}
        </p>
      )}
    </section>
  );
}
