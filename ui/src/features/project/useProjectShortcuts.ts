import { useEffect } from 'react';
import { runProjectCommand } from '../../bridge/engine';
import type { ProjectCommand } from '../../bridge/messages';

/** The File menu shortcuts (docs/PLAN_M6.md): Cmd/Ctrl+N, O, S and Shift+S. The WebView gets the
    keys before the native menu, so they go to the app from here. */
export function useProjectShortcuts() {
  useEffect(() => {
    const handleKeyDown = (event: KeyboardEvent) => {
      if (!(event.metaKey || event.ctrlKey) || event.altKey) return;
      const key = event.key.toLowerCase();
      let command: ProjectCommand | null = null;
      if (key === 'n' && !event.shiftKey) command = 'new';
      else if (key === 'o' && !event.shiftKey) command = 'open';
      else if (key === 's') command = event.shiftKey ? 'saveAs' : 'save';
      if (command === null) return;
      event.preventDefault();
      if (!event.repeat) void runProjectCommand(command);
    };

    window.addEventListener('keydown', handleKeyDown);
    return () => {
      window.removeEventListener('keydown', handleKeyDown);
    };
  }, []);
}
