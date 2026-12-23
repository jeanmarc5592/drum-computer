import { useState } from 'react';
import { createPattern } from '../../bridge/engine';
import { patternLimits } from '../../bridge/messages';
import { Button } from '../../components/ui/Button';
import { fieldClass } from '../../components/ui/styles';
import { useAppStore } from '../../store/appStore';

const barChoices = Array.from({ length: Math.min(16, patternLimits.maxBars) }, (_, i) => i + 1);

export function NewPatternForm({ onClose }: { onClose: () => void }) {
  const edited = useAppStore((state) => state.patternEdited);
  const [bars, setBars] = useState(2);

  return (
    <div role="group" aria-label="New pattern" className="flex flex-wrap items-center gap-3">
      <label className="flex items-center gap-2 text-ink-muted">
        Bars
        <select
          value={bars}
          onChange={(event) => {
            setBars(Number(event.target.value));
          }}
          className={fieldClass}
        >
          {barChoices.map((value) => (
            <option key={value} value={value}>
              {value}
            </option>
          ))}
        </select>
      </label>
      {edited && <span className="text-danger">The current pattern has unsaved changes.</span>}
      <Button
        variant="primary"
        onClick={() => {
          createPattern(bars);
          onClose();
        }}
      >
        {edited ? 'Discard and create' : 'Create'}
      </Button>
      <Button onClick={onClose}>Cancel</Button>
    </div>
  );
}
