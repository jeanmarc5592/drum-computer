import { AppShell } from './components/layout/AppShell';
import { Tabs } from './components/ui/Tabs';
import { ConnectionPanel } from './features/connection/ConnectionPanel';
import { PatternEditor } from './features/editor/PatternEditor';
import { GroovePanel } from './features/groove/GroovePanel';
import { KitPanel } from './features/kit/KitPanel';
import { PadGrid } from './features/kit/PadGrid';
import { GrooveLibrary } from './features/library/GrooveLibrary';
import { TransportBar } from './features/transport/TransportBar';

export function App() {
  return (
    <AppShell
      topBar={
        <>
          <div className="w-[212px] shrink-0">
            <h1 className="text-sm font-bold tracking-[0.2em] uppercase">Drum Computer</h1>
            <p className="mt-1 font-mono text-[10px] tracking-[0.1em] text-ink-faint">
              ROCK / METAL
            </p>
          </div>
          <div className="min-w-0 flex-1 py-3">
            <TransportBar />
          </div>
        </>
      }
      library={<GrooveLibrary />}
      pads={
        <>
          <KitPanel />
          <PadGrid />
          <ConnectionPanel />
        </>
      }
    >
      <Tabs
        label="Work area"
        tabs={[
          {
            id: 'editor',
            label: 'Editor',
            content: (
              <div className="flex flex-col gap-4 px-5 py-4">
                <GroovePanel />
                <PatternEditor />
              </div>
            ),
          },
        ]}
      />
    </AppShell>
  );
}
