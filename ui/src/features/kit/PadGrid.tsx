import { useAppStore } from '../../store/appStore';
import { gmPads } from './gmPads';
import { Pad } from './Pad';

export function PadGrid() {
  const availableNotes = useAppStore((state) => state.kit.availableNotes);

  return (
    <section aria-labelledby="pads-heading" className="flex flex-col gap-4">
      <h2 id="pads-heading" className="text-lg font-semibold">
        Pads
      </h2>
      <p className="text-sm text-ink-muted">
        Click higher on a pad to play louder. Enter or Space plays a focused pad.
      </p>
      <div className="grid max-w-3xl grid-cols-4 gap-3 sm:grid-cols-6">
        {gmPads.map((pad) => (
          <Pad key={pad.note} pad={pad} enabled={availableNotes.includes(pad.note)} />
        ))}
      </div>
    </section>
  );
}
