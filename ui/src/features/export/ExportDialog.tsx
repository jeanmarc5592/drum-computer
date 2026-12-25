import { useEffect, useEffectEvent, useId, useRef, useState } from 'react';
import { cancelExport, startAudioExport, startMidiExport } from '../../bridge/engine';
import { exportLimits, type ExportBitDepth, type ExportSampleRate } from '../../bridge/messages';
import { Button } from '../../components/ui/Button';
import { SegmentedControl } from '../../components/ui/SegmentedControl';
import { fieldClass, panelLabelClass } from '../../components/ui/styles';
import { useAppStore } from '../../store/appStore';

type Format = 'wav' | 'midi';

const sampleRateLabels: Record<ExportSampleRate, string> = {
  44100: '44.1 kHz',
  48000: '48 kHz',
  96000: '96 kHz',
};

const bitDepthLabels: Record<ExportBitDepth, string> = {
  16: '16 bit',
  24: '24 bit',
  32: '32 bit float',
};

/** The export dialog (docs/PLAN_M6.md): the song (Arranger tab) or the pattern (Editor tab) as a
    WAV file with a progress bar, or as a MIDI file. */
export function ExportDialog() {
  const subject = useAppStore((state) => state.exportDialog);
  const status = useAppStore((state) => state.exportStatus);
  const loopRange = useAppStore((state) => state.song.loopRange);
  const close = useAppStore((state) => state.exportDialogClosed);
  const titleId = useId();
  const dialogRef = useRef<HTMLDivElement>(null);

  const [format, setFormat] = useState<Format>('wav');
  const [loopRangeOnly, setLoopRangeOnly] = useState(false);
  const [repeatsText, setRepeatsText] = useState('4');
  const [sampleRate, setSampleRate] = useState<ExportSampleRate>(48000);
  const [bitDepth, setBitDepth] = useState<ExportBitDepth>(24);
  const [humanize, setHumanize] = useState(false);

  const busy = status.kind === 'starting' || status.kind === 'running';

  const onEscape = useEffectEvent((event: globalThis.KeyboardEvent) => {
    if (event.key !== 'Escape' || busy) return;
    event.stopPropagation();
    close();
  });

  // The dialog takes the focus when it opens, so the keyboard starts inside it; Escape closes it
  // unless an export is running.
  useEffect(() => {
    if (subject === null) return;
    dialogRef.current?.focus();
    const listener = (event: globalThis.KeyboardEvent) => {
      onEscape(event);
    };
    document.addEventListener('keydown', listener);
    return () => {
      document.removeEventListener('keydown', listener);
    };
  }, [subject]);

  if (subject === null) return null;

  const useLoop = loopRangeOnly && loopRange !== null;

  const start = () => {
    // Repeats out of range or empty fall back into 1–64 (4 when empty).
    const typed = Number.parseInt(repeatsText, 10);
    const repeats = Number.isFinite(typed) ? typed : 4;
    const options = { loopRangeOnly: useLoop, repeats };
    if (format === 'wav') void startAudioExport({ ...options, sampleRate, bitDepth });
    else void startMidiExport({ ...options, humanize });
  };

  return (
    <div className="fixed inset-0 z-50 flex items-center justify-center bg-black/60">
      <div
        ref={dialogRef}
        role="dialog"
        aria-modal="true"
        aria-labelledby={titleId}
        tabIndex={-1}
        className="flex w-[440px] flex-col gap-4 rounded-lg border border-line-strong bg-panel p-5 shadow-[0_12px_40px_#000] focus-visible:outline-none"
      >
        <h2 id={titleId} className="text-sm font-semibold">
          {subject === 'song' ? 'Export song' : 'Export pattern'}
        </h2>

        {status.kind === 'running' || status.kind === 'starting' ? (
          <div className="flex flex-col gap-3">
            <div
              role="progressbar"
              aria-label="Export progress"
              aria-valuemin={0}
              aria-valuemax={100}
              aria-valuenow={status.kind === 'running' ? Math.round(status.fraction * 100) : 0}
              className="h-2 w-full overflow-hidden rounded-full bg-well"
            >
              <div
                className="h-full bg-accent"
                style={{
                  width: `${String(status.kind === 'running' ? status.fraction * 100 : 0)}%`,
                }}
              />
            </div>
            <p className="text-ink-muted">
              {status.kind === 'running' ? 'Rendering…' : 'Choose where to save the file.'}
            </p>
            <div className="flex justify-end">
              <Button
                disabled={status.kind !== 'running'}
                onClick={() => {
                  void cancelExport();
                }}
              >
                Cancel export
              </Button>
            </div>
          </div>
        ) : status.kind === 'done' ? (
          <div className="flex flex-col gap-3">
            <p role="status" className="break-all text-ink-soft">
              Saved to {status.path}
            </p>
            <div className="flex justify-end">
              <Button variant="primary" onClick={close}>
                Close
              </Button>
            </div>
          </div>
        ) : (
          <>
            <div className="flex flex-col gap-1.5">
              <span className={panelLabelClass}>Format</span>
              <SegmentedControl
                label="Format"
                options={[
                  { value: 'wav', label: 'WAV audio' },
                  { value: 'midi', label: 'MIDI' },
                ]}
                value={format}
                onChange={(value) => {
                  setFormat(value === 'midi' ? 'midi' : 'wav');
                }}
              />
            </div>

            {subject === 'song' ? (
              <div className="flex flex-col gap-1.5">
                <span className={panelLabelClass}>Range</span>
                <SegmentedControl
                  label="Range"
                  options={[
                    { value: 'all', label: 'Whole song' },
                    ...(loopRange === null
                      ? []
                      : [
                          {
                            value: 'loop',
                            label: `Loop: bars ${String(loopRange.startBar + 1)}–${String(loopRange.endBar)}`,
                          },
                        ]),
                  ]}
                  value={useLoop ? 'loop' : 'all'}
                  onChange={(value) => {
                    setLoopRangeOnly(value === 'loop');
                  }}
                />
              </div>
            ) : (
              <label className="flex items-center gap-2 text-ink-muted">
                Repeats
                <input
                  type="number"
                  min={1}
                  max={exportLimits.maxRepeats}
                  value={repeatsText}
                  onChange={(event) => {
                    setRepeatsText(event.target.value);
                  }}
                  className={`${fieldClass} w-20 font-mono`}
                />
              </label>
            )}

            {format === 'wav' ? (
              <div className="flex gap-4">
                <label className="flex items-center gap-2 text-ink-muted">
                  Sample rate
                  <select
                    value={sampleRate}
                    onChange={(event) => {
                      const value = exportLimits.sampleRates.find(
                        (rate) => String(rate) === event.target.value,
                      );
                      if (value !== undefined) setSampleRate(value);
                    }}
                    className={fieldClass}
                  >
                    {exportLimits.sampleRates.map((rate) => (
                      <option key={rate} value={rate}>
                        {sampleRateLabels[rate]}
                      </option>
                    ))}
                  </select>
                </label>
                <label className="flex items-center gap-2 text-ink-muted">
                  Bit depth
                  <select
                    value={bitDepth}
                    onChange={(event) => {
                      const value = exportLimits.bitDepths.find(
                        (depth) => String(depth) === event.target.value,
                      );
                      if (value !== undefined) setBitDepth(value);
                    }}
                    className={fieldClass}
                  >
                    {exportLimits.bitDepths.map((depth) => (
                      <option key={depth} value={depth}>
                        {bitDepthLabels[depth]}
                      </option>
                    ))}
                  </select>
                </label>
              </div>
            ) : (
              <label className="flex items-center gap-2 text-ink-muted">
                <input
                  type="checkbox"
                  checked={humanize}
                  onChange={(event) => {
                    setHumanize(event.target.checked);
                  }}
                  className="size-4 accent-accent"
                />
                Include humanize
              </label>
            )}

            {status.kind === 'failed' && (
              <p role="alert" className="text-danger">
                {status.error}
              </p>
            )}

            <div className="flex justify-end gap-2">
              <Button onClick={close}>Cancel</Button>
              <Button variant="primary" onClick={start}>
                Export…
              </Button>
            </div>
          </>
        )}
      </div>
    </div>
  );
}
