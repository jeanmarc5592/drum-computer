import { panelLabelClass } from '../../components/ui/styles';
import { useAppStore } from '../../store/appStore';
import { gmPads, type GmPad } from './gmPads';
import { Pad } from './Pad';

/** The pads in three columns, laid out like a kit: cymbals, hi-hats and ride, toms, then snare,
    kick and pedal hi-hat. */
const padLayout = [49, 57, 52, 46, 42, 51, 48, 45, 43, 38, 36, 44];
const layoutPads = padLayout
  .map((note) => gmPads.find((pad) => pad.note === note))
  .filter((pad): pad is GmPad => pad !== undefined);

export function PadGrid() {
  const availableNotes = useAppStore((state) => state.kit.availableNotes);

  return (
    <section aria-labelledby="pads-heading" className="flex flex-col gap-3">
      <h2 id="pads-heading" className={panelLabelClass}>
        Pads
      </h2>
      <div className="grid grid-cols-3 gap-2">
        {layoutPads.map((pad) => (
          <Pad key={pad.note} pad={pad} enabled={availableNotes.includes(pad.note)} />
        ))}
      </div>
      <p className="text-[11px] leading-relaxed text-ink-muted">
        Click higher on a pad to play louder. Enter plays a focused pad.
      </p>
    </section>
  );
}
