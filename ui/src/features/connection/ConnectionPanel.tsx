import { Button } from '../../components/ui/Button';
import { panelLabelClass } from '../../components/ui/styles';
import { pingEngine } from '../../bridge/engine';
import { useAppStore } from '../../store/appStore';

export function ConnectionPanel() {
  const engineStatus = useAppStore((state) => state.engineStatus);
  const engineInfo = useAppStore((state) => state.engineInfo);
  const ping = useAppStore((state) => state.ping);

  return (
    <section
      aria-labelledby="engine-heading"
      className="mt-auto flex flex-col gap-2 border-t border-line pt-3 text-[11px]"
    >
      <h2 id="engine-heading" className={panelLabelClass}>
        Engine
      </h2>

      <p className="text-ink-muted">
        {engineStatus === 'connecting' && 'Waiting for engine…'}
        {engineStatus === 'unavailable' && 'Engine unavailable'}
        {engineStatus === 'connected' &&
          engineInfo !== null &&
          `Connected: Drum Computer ${engineInfo.appVersion}, ${engineInfo.juceVersion}`}
      </p>

      <div className="flex flex-wrap items-center gap-2">
        <Button
          className="h-[26px] px-2 text-[11px]"
          onClick={() => {
            void pingEngine('Hello from the UI');
          }}
          disabled={ping.state === 'pending'}
        >
          Ping engine
        </Button>

        {ping.state === 'replied' && <output>Engine replied: {ping.reply}</output>}
        {ping.state === 'failed' && (
          <p role="alert" className="text-danger">
            Ping failed: {ping.error}
          </p>
        )}
      </div>
    </section>
  );
}
