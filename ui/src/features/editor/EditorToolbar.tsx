import { useState } from 'react';
import { createPattern, editPattern, redoPattern, undoPattern } from '../../bridge/engine';
import { patternLimits } from '../../bridge/messages';
import { Button } from '../../components/ui/Button';
import { useAppStore } from '../../store/appStore';
import { barCount, resizePattern, resolutions } from './gridModel';

const barChoices = Array.from({ length: patternLimits.maxBars }, (_, index) => index + 1);
const newPatternBarChoices = barChoices.slice(0, 16);
const selectClass = 'rounded-md bg-surface px-2 py-1';

function NewPatternForm({ onClose }: { onClose: () => void }) {
  const edited = useAppStore((state) => state.patternEdited);
  const [bars, setBars] = useState(2);

  return (
    <div
      role="group"
      aria-label="New pattern"
      className="flex flex-wrap items-center gap-3 text-sm"
    >
      <label className="flex items-center gap-2">
        Bars
        <select
          value={bars}
          onChange={(event) => {
            setBars(Number(event.target.value));
          }}
          className={selectClass}
        >
          {newPatternBarChoices.map((value) => (
            <option key={value} value={value}>
              {value}
            </option>
          ))}
        </select>
      </label>
      {edited && <span className="text-danger">The current pattern has unsaved changes.</span>}
      <Button
        onClick={() => {
          createPattern(bars);
          onClose();
        }}
      >
        {edited ? 'Discard and create' : 'Create'}
      </Button>
      <Button variant="secondary" onClick={onClose}>
        Cancel
      </Button>
    </div>
  );
}

export function EditorToolbar() {
  const pattern = useAppStore((state) => state.pattern);
  const resolutionTicks = useAppStore((state) => state.resolutionTicks);
  const resolutionChanged = useAppStore((state) => state.resolutionChanged);
  const canUndo = useAppStore((state) => state.undoStack.length > 0);
  const canRedo = useAppStore((state) => state.redoStack.length > 0);
  const [creating, setCreating] = useState(false);

  return (
    <div className="flex flex-col gap-3">
      <div className="flex flex-wrap items-center gap-4 text-sm">
        <label className="flex items-center gap-2">
          Grid
          <select
            value={resolutionTicks}
            onChange={(event) => {
              resolutionChanged(Number(event.target.value));
            }}
            className={selectClass}
          >
            {resolutions.map((resolution) => (
              <option key={resolution.ticks} value={resolution.ticks}>
                {resolution.label}
              </option>
            ))}
          </select>
        </label>

        {pattern !== null && (
          <label className="flex items-center gap-2">
            Length
            <select
              value={barCount(pattern)}
              onChange={(event) => {
                const bars = Number(event.target.value);
                editPattern((current) => resizePattern(current, bars));
              }}
              className={selectClass}
            >
              {barChoices.map((value) => (
                <option key={value} value={value}>
                  {value === 1 ? '1 bar' : `${String(value)} bars`}
                </option>
              ))}
            </select>
          </label>
        )}

        <Button variant="secondary" disabled={!canUndo} onClick={undoPattern}>
          Undo
        </Button>
        <Button variant="secondary" disabled={!canRedo} onClick={redoPattern}>
          Redo
        </Button>
        <Button
          variant="secondary"
          onClick={() => {
            setCreating(true);
          }}
        >
          New pattern…
        </Button>
      </div>

      {creating && (
        <NewPatternForm
          onClose={() => {
            setCreating(false);
          }}
        />
      )}
    </div>
  );
}
