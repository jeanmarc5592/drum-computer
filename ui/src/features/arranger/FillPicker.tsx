import { setClipFillFromLibrary } from '../../bridge/engine';
import { fieldClass } from '../../components/ui/styles';
import { useAppStore } from '../../store/appStore';
import type { Clip } from './songModel';

/** "Fill at the end": None or a library groove, Fill grooves first (docs/PLAN_M5.md). */
export function FillPicker({ clip }: { clip: Clip }) {
  const grooves = useAppStore((state) => state.libraryGrooves);
  const fills = grooves.filter((groove) => groove.part === 'Fill');
  const others = grooves.filter((groove) => groove.part !== 'Fill');
  const current =
    clip.fill === null
      ? ''
      : (grooves.find((groove) => groove.name === clip.fill?.name)?.id ?? 'current');

  return (
    <select
      aria-label="Fill at the end"
      value={current}
      onChange={(event) => {
        const id = event.target.value;
        if (id === 'current') return;
        void setClipFillFromLibrary(clip.id, id === '' ? null : id);
      }}
      className={fieldClass}
    >
      <option value="">None</option>
      {current === 'current' && <option value="current">{clip.fill?.name}</option>}
      {fills.length > 0 && (
        <optgroup label="Fills">
          {fills.map((groove) => (
            <option key={groove.id} value={groove.id}>
              {groove.name}
            </option>
          ))}
        </optgroup>
      )}
      {others.length > 0 && (
        <optgroup label="Other grooves">
          {others.map((groove) => (
            <option key={groove.id} value={groove.id}>
              {`${groove.name} (${groove.part})`}
            </option>
          ))}
        </optgroup>
      )}
    </select>
  );
}
