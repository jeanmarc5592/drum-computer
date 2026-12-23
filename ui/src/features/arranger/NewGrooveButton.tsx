import { useState } from 'react';
import { createClipAtPlayhead } from '../../bridge/engine';
import { Button } from '../../components/ui/Button';
import { fieldClass } from '../../components/ui/styles';

const barChoices = Array.from({ length: 16 }, (_, index) => index + 1);

/** "+ New groove": asks for the bars and places an empty clip at the playhead. */
export function NewGrooveButton() {
  const [open, setOpen] = useState(false);
  const [bars, setBars] = useState(4);

  if (!open)
    return (
      <Button
        variant="primary"
        onClick={() => {
          setOpen(true);
        }}
      >
        + New groove
      </Button>
    );

  return (
    <div role="group" aria-label="New groove" className="flex items-center gap-2">
      <label className="flex items-center gap-2">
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
      <Button
        variant="primary"
        onClick={() => {
          setOpen(false);
          void createClipAtPlayhead(bars);
        }}
      >
        Create
      </Button>
      <Button
        onClick={() => {
          setOpen(false);
        }}
      >
        Cancel
      </Button>
    </div>
  );
}
