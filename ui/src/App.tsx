import { AppShell } from './components/layout/AppShell';
import { Tabs } from './components/ui/Tabs';
import { ConnectionPanel } from './features/connection/ConnectionPanel';
import { PatternEditor } from './features/editor/PatternEditor';
import { KitPanel } from './features/kit/KitPanel';
import { PadGrid } from './features/kit/PadGrid';
import { GrooveLibrary } from './features/library/GrooveLibrary';
import { TopBar } from './features/transport/TopBar';

export function App() {
  return (
    <AppShell
      topBar={<TopBar />}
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
            content: <PatternEditor />,
          },
        ]}
      />
    </AppShell>
  );
}
