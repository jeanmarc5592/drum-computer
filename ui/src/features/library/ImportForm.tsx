import { useState } from 'react';
import { importGrooves } from '../../bridge/engine';
import { libraryLimits, songParts } from '../../bridge/messages';
import { Button } from '../../components/ui/Button';
import { useAppStore } from '../../store/appStore';
import { stylesOf } from './libraryModel';

const selectClass = 'rounded-md bg-surface px-2 py-1';

/** Asks for the style and part, then opens the file dialog (docs/PLAN_M4.md, "Import"). */
export function ImportForm({ onClose }: { onClose: () => void }) {
  const grooves = useAppStore((state) => state.libraryGrooves);
  const [style, setStyle] = useState('Rock');
  const [part, setPart] = useState<string>('Verse');
  const trimmedStyle = style.trim();

  return (
    <form
      aria-label="Import MIDI grooves"
      className="flex flex-wrap items-center gap-3 text-sm"
      onSubmit={(event) => {
        event.preventDefault();
        if (trimmedStyle === '') return;
        onClose();
        void importGrooves({ style: trimmedStyle, part });
      }}
    >
      <label className="flex items-center gap-2">
        Style
        <input
          value={style}
          maxLength={libraryLimits.maxStyleLength}
          list="library-styles"
          onChange={(event) => {
            setStyle(event.target.value);
          }}
          className="w-36 rounded-md bg-surface px-2 py-1"
        />
        <datalist id="library-styles">
          {stylesOf(grooves).map((value) => (
            <option key={value} value={value} />
          ))}
        </datalist>
      </label>
      <label className="flex items-center gap-2">
        Part
        <select
          value={part}
          onChange={(event) => {
            setPart(event.target.value);
          }}
          className={selectClass}
        >
          {songParts.map((value) => (
            <option key={value} value={value}>
              {value}
            </option>
          ))}
        </select>
      </label>
      <Button type="submit" disabled={trimmedStyle === ''}>
        Choose files…
      </Button>
      <Button variant="secondary" onClick={onClose}>
        Cancel
      </Button>
    </form>
  );
}
