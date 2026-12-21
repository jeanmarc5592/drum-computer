import { ConnectionPanel } from './features/connection/ConnectionPanel';
import { KitPanel } from './features/kit/KitPanel';
import { PadGrid } from './features/kit/PadGrid';

export function App() {
  return (
    <main className="flex min-h-screen flex-col gap-8 bg-surface p-8 text-ink">
      <h1 className="text-3xl font-bold tracking-tight">Drum Computer</h1>
      <KitPanel />
      <PadGrid />
      <ConnectionPanel />
    </main>
  );
}
