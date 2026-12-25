import { Button } from '../../components/ui/Button';
import { cn } from '../../lib/cn';
import { Fader } from './Fader';
import { Meter } from './Meter';
import { faderScale, formatDb } from './mixerModel';

interface MasterStripProps {
  gainDb: number;
  limiter: boolean;
  /** How much of the meter is lit, from 0 to 1. */
  level: number;
  /** The limiter's gain reduction since the last meters event, in dB. */
  reductionDb: number;
  onGainChange: (gainDb: number) => void;
  onLimiterChange: (on: boolean) => void;
}

/** The reduction bar fills at 12 dB. */
const FULL_REDUCTION_DB = 12;
const CAP_INSET_PERCENT = 4;

function scaleLabel(db: number): string {
  if (db <= -100) return '−∞';
  if (db > 0) return `+${String(db)}`;
  return db < 0 ? `−${String(-db)}` : '0';
}

/** The master: the limiter switch with its gain reduction, the meter, the scale and the fader. */
export function MasterStrip({
  gainDb,
  limiter,
  level,
  reductionDb,
  onGainChange,
  onLimiterChange,
}: MasterStripProps) {
  const reduction = limiter ? reductionDb : 0;
  return (
    <section
      aria-label="Master"
      className="flex w-[170px] shrink-0 flex-col items-center gap-2.5 rounded-lg border border-[#7a3e12] bg-[#1a140f] px-2.5 py-3"
    >
      <h3 className="text-xs font-bold tracking-[0.12em] uppercase">Master</h3>
      <Button
        variant="hardware"
        aria-pressed={limiter}
        onClick={() => {
          onLimiterChange(!limiter);
        }}
        className="h-[34px] w-[120px] gap-2 rounded-lg text-[11px] font-normal tracking-[0.1em] uppercase"
      >
        <span
          aria-hidden="true"
          className={cn('size-1.5 rounded-full', limiter ? 'bg-accent shadow-led' : 'bg-led-off')}
        />
        Limiter
      </Button>
      <div className="flex w-[120px] flex-col items-center gap-1">
        <span className="self-start text-[10px] tracking-[0.08em] text-ink-muted uppercase">
          Gain reduction
        </span>
        <div
          role="meter"
          aria-label="Limiter gain reduction"
          aria-valuemin={0}
          aria-valuemax={FULL_REDUCTION_DB}
          aria-valuenow={Math.min(FULL_REDUCTION_DB, reduction)}
          aria-valuetext={`${reduction.toFixed(1)} dB`}
          className="flex h-1.5 w-full justify-end rounded-full bg-[#070708] shadow-[inset_0_0_0_1px_var(--color-hardware-line)]"
        >
          <div
            className="h-full rounded-full bg-[#ffa05c]"
            style={{ width: `${String(Math.min(100, (reduction / FULL_REDUCTION_DB) * 100))}%` }}
          />
        </div>
        <span className="font-mono text-[10px] text-led-soft">
          {reduction > 0.05 ? `−${reduction.toFixed(1)} dB` : '0.0 dB'}
        </span>
      </div>
      <div className="flex min-h-0 flex-1 items-stretch gap-1.5 py-1.5">
        <Meter level={level} />
        <div aria-hidden="true" className="relative ml-1 w-[26px]">
          {faderScale.map(({ db, position }) => (
            <span
              key={db}
              className="absolute right-0 -mt-1.5 font-mono text-[9px] leading-3 text-ink-faint"
              style={{
                top: `${String(CAP_INSET_PERCENT + (1 - position) * (100 - 2 * CAP_INSET_PERCENT))}%`,
              }}
            >
              {scaleLabel(db)}
            </span>
          ))}
        </div>
        <Fader label="Master level" gainDb={gainDb} onChange={onGainChange} accent />
      </div>
      <span className="font-mono text-xs text-led-soft">{formatDb(gainDb)}</span>
    </section>
  );
}
