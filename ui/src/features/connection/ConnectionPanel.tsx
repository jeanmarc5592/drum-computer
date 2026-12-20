import { Button } from '../../components/ui/Button';
import { pingEngine } from '../../bridge/engine';
import { useAppStore } from '../../store/appStore';

export function ConnectionPanel() {
  const engineStatus = useAppStore((state) => state.engineStatus);
  const engineInfo = useAppStore((state) => state.engineInfo);
  const ping = useAppStore((state) => state.ping);

  return (
    <section
      aria-labelledby="engine-heading"
      className="flex flex-col gap-4 rounded-lg bg-surface-raised p-6"
    >
      <h2 id="engine-heading" className="text-lg font-semibold">
        Engine
      </h2>

      <p className="text-ink-muted">
        {engineStatus === 'connecting' && 'Waiting for engine…'}
        {engineStatus === 'unavailable' && 'Engine unavailable'}
        {engineStatus === 'connected' &&
          engineInfo !== null &&
          `Connected: Drum Computer ${engineInfo.appVersion}, ${engineInfo.juceVersion}`}
      </p>

      <div className="flex items-center gap-4">
        <Button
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
