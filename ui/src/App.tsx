import { ConnectionPanel } from './features/connection/ConnectionPanel';
import { PatternEditor } from './features/editor/PatternEditor';
import { GroovePanel } from './features/groove/GroovePanel';
import { KitPanel } from './features/kit/KitPanel';
import { GrooveLibrary } from './features/library/GrooveLibrary';
import { PadGrid } from './features/kit/PadGrid';
import { TransportBar } from './features/transport/TransportBar';

export function App() {
  return (
    <main className="flex min-h-screen flex-col gap-8 bg-surface p-8 text-ink">
      <h1 className="text-3xl font-bold tracking-tight">Drum Computer</h1>
      <TransportBar />
      <div className="grid gap-8 lg:grid-cols-2">
        <GroovePanel />
        <KitPanel />
      </div>
      <GrooveLibrary />
      <PatternEditor />
      <PadGrid />
      <ConnectionPanel />
    </main>
  );
}
