import { useState } from 'react';
import { importGrooves } from '../../bridge/engine';
import { libraryLimits, songParts } from '../../bridge/messages';
import { Button } from '../../components/ui/Button';
import { fieldClass } from '../../components/ui/styles';
import { cn } from '../../lib/cn';
import { useAppStore } from '../../store/appStore';
import { stylesOf } from './libraryModel';

const labelClass = 'flex flex-col gap-1 text-[11px] text-ink-muted';

/** Asks for the style and part, then opens the file dialog (docs/PLAN_M4.md, "Import"). */
export function ImportForm({ onClose }: { onClose: () => void }) {
  const grooves = useAppStore((state) => state.libraryGrooves);
  const [style, setStyle] = useState('Rock');
  const [part, setPart] = useState<string>('Verse');
  const trimmedStyle = style.trim();

  return (
    <form
      aria-label="Import MIDI grooves"
      className="flex flex-col gap-2.5 rounded-lg border border-line-strong bg-panel p-3"
      onSubmit={(event) => {
        event.preventDefault();
        if (trimmedStyle === '') return;
        onClose();
        void importGrooves({ style: trimmedStyle, part });
      }}
    >
      <div className="grid grid-cols-2 gap-2">
        <label className={labelClass}>
          Style
          <input
            value={style}
            maxLength={libraryLimits.maxStyleLength}
            list="library-styles"
            onChange={(event) => {
              setStyle(event.target.value);
            }}
            className={cn(fieldClass, 'w-full')}
          />
          <datalist id="library-styles">
            {stylesOf(grooves).map((value) => (
              <option key={value} value={value} />
            ))}
          </datalist>
        </label>
        <label className={labelClass}>
          Part
          <select
            value={part}
            onChange={(event) => {
              setPart(event.target.value);
            }}
            className={cn(fieldClass, 'w-full px-1.5')}
          >
            {songParts.map((value) => (
              <option key={value} value={value}>
                {value}
              </option>
            ))}
          </select>
        </label>
      </div>
      <div className="flex gap-2">
        <Button type="submit" variant="primary" disabled={trimmedStyle === ''}>
          Choose files…
        </Button>
        <Button onClick={onClose}>Cancel</Button>
      </div>
    </form>
  );
}
