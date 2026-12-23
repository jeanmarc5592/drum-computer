import { AppShell } from './components/layout/AppShell';
import { Tabs } from './components/ui/Tabs';
import { PatternEditor } from './features/editor/PatternEditor';
import { PadColumn } from './features/kit/PadColumn';
import { GrooveLibrary } from './features/library/GrooveLibrary';
import { TopBar } from './features/transport/TopBar';

export function App() {
  return (
    <AppShell topBar={<TopBar />} library={<GrooveLibrary />} pads={<PadColumn />}>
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
