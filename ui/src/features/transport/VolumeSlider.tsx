import { useState } from 'react';

interface VolumeSliderProps {
  label: string;
  /** Linear gain 0–1, as the engine reports it. */
  volume: number;
  onChange: (volume: number) => void;
}

/** A 0–100 % slider. While it is being moved it shows its own value, so it does not jump back
    before the engine has confirmed the change. */
export function VolumeSlider({ label, volume, onChange }: VolumeSliderProps) {
  const [dragValue, setDragValue] = useState<number | null>(null);
  const percent = dragValue ?? Math.round(volume * 100);
  const release = () => {
    setDragValue(null);
  };

  return (
    <label className="flex items-center gap-2 text-sm">
      <span>{label}</span>
      <input
        type="range"
        min={0}
        max={100}
        step={1}
        value={percent}
        aria-valuetext={`${String(percent)} %`}
        onChange={(event) => {
          const value = Number(event.target.value);
          setDragValue(value);
          onChange(value / 100);
        }}
        onPointerUp={release}
        onKeyUp={release}
        onBlur={release}
        className="w-28 accent-accent"
      />
      <span className="w-10 text-right text-ink-muted tabular-nums" aria-hidden="true">
        {percent} %
      </span>
    </label>
  );
}
