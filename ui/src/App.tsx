import { AppShell } from './components/layout/AppShell';
import { createClip, openClipInEditor, selectWorkTab } from './bridge/engine';
import { Tabs } from './components/ui/Tabs';
import { Arranger } from './features/arranger/Arranger';
import { FillPicker } from './features/arranger/FillPicker';
import { LibraryDragGhost } from './features/arranger/LibraryDragGhost';
import { NewGrooveButton } from './features/arranger/NewGrooveButton';
import { ExportDialog } from './features/export/ExportDialog';
import { ProjectNotice } from './features/project/ProjectNotice';
import { useProjectShortcuts } from './features/project/useProjectShortcuts';
import { PatternEditor } from './features/editor/PatternEditor';
import { PadColumn } from './features/kit/PadColumn';
import { GrooveLibrary } from './features/library/GrooveLibrary';
import { Mixer } from './features/mixer/Mixer';
import { TopBar } from './features/transport/TopBar';
import { useAppStore } from './store/appStore';

export function App() {
  const workTab = useAppStore((state) => state.workTab);
  const mixerLibraryOpen = useAppStore((state) => state.mixerLibraryOpen);
  const toggleLibrary = useAppStore((state) => state.mixerLibraryToggled);
  useProjectShortcuts();

  return (
    <AppShell
      topBar={<TopBar />}
      library={<GrooveLibrary />}
      {...(workTab === 'editor' ? { pads: <PadColumn /> } : {})}
      {...(workTab === 'mixer'
        ? { libraryFolded: !mixerLibraryOpen, onToggleLibrary: toggleLibrary }
        : {})}
    >
      <ProjectNotice />
      <Tabs
        label="Work area"
        selectedId={workTab}
        onSelect={(id) => {
          void selectWorkTab(id === 'arranger' || id === 'mixer' ? id : 'editor');
        }}
        tabs={[
          {
            id: 'editor',
            label: 'Editor',
            content: <PatternEditor />,
          },
          {
            id: 'arranger',
            label: 'Arranger',
            content: (
              <Arranger
                onOpenClip={(id) => {
                  void openClipInEditor(id);
                }}
                onCreateAt={(bar, freeBars) => {
                  void createClip(bar, freeBars);
                }}
                newGroove={<NewGrooveButton />}
                fillPicker={(clip) => <FillPicker clip={clip} />}
              />
            ),
          },
          { id: 'mixer', label: 'Mixer', content: <Mixer /> },
        ]}
      />
      <LibraryDragGhost />
      <ExportDialog />
    </AppShell>
  );
}
