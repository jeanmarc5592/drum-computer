import { panelLabelClass } from '../../components/ui/styles';
import { useAppStore } from '../../store/appStore';
import { gmPads, type GmPad } from './gmPads';
import { Pad } from './Pad';
import { padDisplayName } from './padNames';

/** The pads in three columns, laid out like a kit: cymbals, hi-hats and ride, toms, then snare,
    kick and pedal hi-hat. */
const padLayout = [49, 57, 52, 46, 42, 51, 48, 45, 43, 38, 36, 44];
const layoutPads = padLayout
  .map((note) => gmPads.find((pad) => pad.note === note))
  .filter((pad): pad is GmPad => pad !== undefined);

export function PadGrid() {
  const availableNotes = useAppStore((state) => state.kit.availableNotes);
  const padSamples = useAppStore((state) => state.kit.padSamples);
  const padNames = useAppStore((state) => state.padNames);
  const failed = padSamples.filter((sample) => sample.status === 'error');

  return (
    <section aria-labelledby="pads-heading" className="flex flex-col gap-3">
      <h2 id="pads-heading" className={panelLabelClass}>
        Pads
      </h2>
      <div className="grid grid-cols-3 gap-2">
        {layoutPads.map((pad) => (
          <Pad
            key={pad.note}
            pad={pad}
            enabled={availableNotes.includes(pad.note)}
            sample={padSamples.find((sample) => sample.note === pad.note)}
            displayName={padDisplayName(pad, padNames, padSamples)}
            renamed={padNames[pad.note] !== undefined}
          />
        ))}
      </div>
      {failed.length > 0 && (
        <ul role="alert" className="flex flex-col gap-1 text-xs text-danger">
          {failed.map((sample) => (
            <li key={sample.note}>{sample.error}</li>
          ))}
        </ul>
      )}
      <p className="text-[11px] leading-relaxed text-ink-muted">
        Click higher on a pad to play louder. Enter plays a focused pad. Put your own sample on a
        pad with its ⋯ button.
      </p>
    </section>
  );
}
