import type { Playhead, TimeSignature } from '../../bridge/messages';
import { cn } from '../../lib/cn';
import { LedLabel } from './LedLabel';
import { positionDigits, positionText } from './position';
import { TempoField } from './TempoField';
import { TimeSignaturePicker } from './TimeSignaturePicker';

export interface DisplayMessage {
  label: string;
  text: string;
  /** Shown in danger and announced as an alert. */
  isError?: boolean;
}

interface LedDisplayProps {
  bpm: number;
  onTempoChange: (bpm: number) => void;
  onTempoInvalid: (message: string) => void;
  playhead: Playhead;
  timeSignature: TimeSignature;
  onTimeSignatureChange: (timeSignature: TimeSignature) => void;
  /** The time signature comes from the song's clips (Arranger tab). */
  timeSignatureLocked?: boolean;
  message: DisplayMessage;
}

const digitsClass = 'font-mono text-[30px] leading-none font-bold text-led text-shadow-led';

/** The LED display of the top bar: tempo, position, time signature and a text line that says
    what is playing, or shows an error (docs/BRAND.md). */
export function LedDisplay({
  bpm,
  onTempoChange,
  onTempoInvalid,
  playhead,
  timeSignature,
  onTimeSignatureChange,
  timeSignatureLocked = false,
  message,
}: LedDisplayProps) {
  return (
    <div className="flex h-[68px] min-w-0 flex-1 items-center gap-4 rounded-lg border border-hardware-line bg-well px-5 inset-shadow-display min-[1360px]:gap-6">
      <TempoField bpm={bpm} onChange={onTempoChange} onInvalid={onTempoInvalid} />

      <div className="flex shrink-0 flex-col">
        <LedLabel>Position</LedLabel>
        <p role="status" className={digitsClass}>
          <span aria-hidden="true">{positionDigits(playhead)}</span>
          <span className="sr-only">{positionText(playhead)}</span>
        </p>
      </div>

      <TimeSignaturePicker
        timeSignature={timeSignature}
        onChange={onTimeSignatureChange}
        disabled={timeSignatureLocked}
      />

      <div className="flex min-w-0 flex-1 flex-col">
        <LedLabel>{message.label}</LedLabel>
        <p
          role={message.isError === true ? 'alert' : undefined}
          title={message.text}
          className={cn(
            'mt-1.5 truncate font-mono text-base',
            message.isError === true ? 'text-danger' : 'text-led-soft',
          )}
        >
          {message.text}
        </p>
      </div>
    </div>
  );
}
