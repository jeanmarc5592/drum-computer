import { ConnectionPanel } from '../connection/ConnectionPanel';
import { KitPanel } from './KitPanel';
import { PadGrid } from './PadGrid';

interface PadColumnProps {
  /** Shows the engine panel of M0 (ping, versions). Vite's dev server serves only Debug builds. */
  debug?: boolean;
}

/** The right column of the editor: the kit loader on top, then the pads. */
export function PadColumn({ debug = import.meta.env.DEV }: PadColumnProps) {
  return (
    <div className="flex min-h-full flex-col gap-4">
      <KitPanel />
      <PadGrid />
      {debug && <ConnectionPanel />}
    </div>
  );
}
