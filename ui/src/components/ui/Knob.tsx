import {
  useEffect,
  useEffectEvent,
  useId,
  useRef,
  useState,
  type KeyboardEvent,
  type PointerEvent,
} from 'react';
import { blockTextSelection } from '../../lib/blockTextSelection';
import { cn } from '../../lib/cn';

interface KnobProps {
  /** The slider's accessible name, and the visible label unless there is a caption. */
  label: string;
  /** A shorter visible label under the knob, such as VOLUME for "Groove volume". */
  caption?: string;
  /** The confirmed value, as the engine reports it. */
  value: number;
  min: number;
  max: number;
  /** Size of one arrow-key or wheel step; values snap to it. Default 1. */
  step?: number;
  /** Size of a Page Up/Down step. Default ten steps. */
  bigStep?: number;
  /** The value a double-click resets to. */
  defaultValue: number;
  /** Text for screen readers and the tooltip, such as "72 %" or "±8 ms". */
  formatValue: (value: number) => string;
  onChange: (value: number) => void;
  /** The arc grows from the centre of the range, for pan. */
  bipolar?: boolean;
  /** Where the value shows while the knob has the focus: over the knob, or under its label where
      the window ends above the knob. Default above. */
  tooltipSide?: 'above' | 'below';
  className?: string;
}

/** Pixels of vertical drag that sweep the whole range. Shift makes the drag ten times finer. */
const DRAG_PIXELS_FOR_FULL_RANGE = 200;
const FINE_DRAG_FACTOR = 0.1;

/** The arc spans 270°, from -135° (min) to +135° (max), measured clockwise from the top. */
const ARC_START_DEGREES = -135;
const ARC_SWEEP_DEGREES = 270;

const SIZE = 52;
const CENTER = SIZE / 2;
const ARC_RADIUS = 22;
const CAP_RADIUS = 15;

function decimalsOf(step: number): number {
  const text = String(step);
  const dot = text.indexOf('.');
  return dot === -1 ? 0 : text.length - dot - 1;
}

function pointOnCircle(radius: number, degrees: number) {
  const radians = (degrees * Math.PI) / 180;
  return { x: CENTER + radius * Math.sin(radians), y: CENTER - radius * Math.cos(radians) };
}

function arcPath(radius: number, fromDegrees: number, toDegrees: number): string {
  const start = pointOnCircle(radius, fromDegrees);
  const end = pointOnCircle(radius, toDegrees);
  const largeArc = toDegrees - fromDegrees > 180 ? 1 : 0;
  return `M ${String(start.x)} ${String(start.y)} A ${String(radius)} ${String(radius)} 0 ${String(largeArc)} 1 ${String(end.x)} ${String(end.y)}`;
}

/** A rotary control with a 270° arc, as on the front of a drum machine (docs/BRAND.md). Drag
    vertically (Shift for fine steps), use the mouse wheel or the keyboard; double-click resets.
    While it is being moved, and until it loses the focus, it shows its own value, so it does not
    jump back or lose steps before the engine has confirmed a change. */
export function Knob({
  label,
  caption,
  value,
  min,
  max,
  step = 1,
  bigStep = step * 10,
  defaultValue,
  formatValue,
  onChange,
  bipolar = false,
  tooltipSide = 'above',
  className,
}: KnobProps) {
  const labelId = useId();
  const knobRef = useRef<HTMLDivElement>(null);
  const [pending, setPending] = useState<number | null>(null);
  /** The unsnapped value during a drag, so small moves add up. */
  const drag = useRef<{ pointerId: number; lastY: number; raw: number } | null>(null);

  const shown = pending ?? value;
  const decimals = decimalsOf(step);

  const clamp = (next: number) => Math.min(max, Math.max(min, next));
  const snap = (next: number) =>
    Number((min + Math.round((clamp(next) - min) / step) * step).toFixed(decimals));

  const commit = (next: number) => {
    const snapped = clamp(snap(next));
    setPending(snapped);
    if (snapped !== shown) onChange(snapped);
  };

  const release = () => {
    setPending(null);
  };

  const onWheel = useEffectEvent((event: WheelEvent) => {
    if (event.deltaY === 0) return;
    event.preventDefault();
    commit(shown + (event.deltaY < 0 ? step : -step));
  });

  // React registers wheel listeners as passive, so the page would scroll along with the knob.
  useEffect(() => {
    const knob = knobRef.current;
    if (knob === null) return;
    const listener = (event: WheelEvent) => {
      onWheel(event);
    };
    knob.addEventListener('wheel', listener, { passive: false });
    return () => {
      knob.removeEventListener('wheel', listener);
    };
  }, []);

  const handleKeyDown = (event: KeyboardEvent<HTMLDivElement>) => {
    const targets: Record<string, number> = {
      ArrowUp: shown + step,
      ArrowRight: shown + step,
      ArrowDown: shown - step,
      ArrowLeft: shown - step,
      PageUp: shown + bigStep,
      PageDown: shown - bigStep,
      Home: min,
      End: max,
    };
    const target = targets[event.key];
    if (target === undefined) return;
    event.preventDefault();
    commit(target);
  };

  const handlePointerDown = (event: PointerEvent<HTMLDivElement>) => {
    if (event.button !== 0) return;
    event.currentTarget.setPointerCapture(event.pointerId);
    blockTextSelection();
    drag.current = { pointerId: event.pointerId, lastY: event.clientY, raw: shown };
  };

  const handlePointerMove = (event: PointerEvent<HTMLDivElement>) => {
    const current = drag.current;
    if (current?.pointerId !== event.pointerId) return;
    const factor = event.shiftKey ? FINE_DRAG_FACTOR : 1;
    const delta = ((current.lastY - event.clientY) / DRAG_PIXELS_FOR_FULL_RANGE) * (max - min);
    current.raw = clamp(current.raw + delta * factor);
    current.lastY = event.clientY;
    commit(current.raw);
  };

  const endDrag = (event: PointerEvent<HTMLDivElement>) => {
    if (drag.current?.pointerId !== event.pointerId) return;
    drag.current = null;
    event.currentTarget.releasePointerCapture(event.pointerId);
    release();
  };

  const fraction = max > min ? (shown - min) / (max - min) : 0;
  const valueDegrees = ARC_START_DEGREES + fraction * ARC_SWEEP_DEGREES;
  const pointerTip = pointOnCircle(CAP_RADIUS - 3, valueDegrees);
  const pointerBase = pointOnCircle(CAP_RADIUS - 9, valueDegrees);
  const valueText = formatValue(shown);

  return (
    <div className={cn('relative flex flex-col items-center gap-1.5', className)}>
      <div
        ref={knobRef}
        role="slider"
        tabIndex={0}
        aria-labelledby={labelId}
        aria-valuemin={min}
        aria-valuemax={max}
        aria-valuenow={shown}
        aria-valuetext={valueText}
        onKeyDown={handleKeyDown}
        onBlur={release}
        onPointerDown={handlePointerDown}
        onPointerMove={handlePointerMove}
        onPointerUp={endDrag}
        onPointerCancel={endDrag}
        onPointerLeave={() => {
          if (drag.current === null) release();
        }}
        onDoubleClick={() => {
          commit(defaultValue);
        }}
        className="peer size-[52px] cursor-ns-resize touch-none rounded-full select-none focus-visible:outline-2 focus-visible:outline-offset-2 focus-visible:outline-accent"
      >
        <svg
          viewBox={`0 0 ${String(SIZE)} ${String(SIZE)}`}
          className="size-full"
          aria-hidden="true"
        >
          <path
            d={arcPath(ARC_RADIUS, ARC_START_DEGREES, ARC_START_DEGREES + ARC_SWEEP_DEGREES)}
            fill="none"
            strokeWidth={4}
            strokeLinecap="round"
            className="stroke-hardware-line"
          />
          {(bipolar ? valueDegrees !== 0 : fraction > 0) && (
            <path
              d={arcPath(
                ARC_RADIUS,
                bipolar ? Math.min(0, valueDegrees) : ARC_START_DEGREES,
                bipolar ? Math.max(0, valueDegrees) : valueDegrees,
              )}
              fill="none"
              strokeWidth={4}
              strokeLinecap="round"
              className="stroke-accent"
            />
          )}
          <circle
            cx={CENTER}
            cy={CENTER}
            r={CAP_RADIUS}
            className="fill-knob-cap stroke-line-strong"
          />
          <line
            x1={pointerBase.x}
            y1={pointerBase.y}
            x2={pointerTip.x}
            y2={pointerTip.y}
            strokeWidth={2}
            strokeLinecap="round"
            className="stroke-white"
          />
        </svg>
      </div>
      <span
        id={labelId}
        aria-label={caption === undefined ? undefined : label}
        className="text-[10px] tracking-[0.1em] whitespace-nowrap text-ink-muted uppercase"
      >
        {caption ?? label}
      </span>
      <span
        aria-hidden="true"
        className={cn(
          'pointer-events-none invisible absolute left-1/2 -translate-x-1/2 rounded-sm border border-hardware-line bg-well px-1.5 py-0.5 font-mono text-[10px] whitespace-nowrap text-led peer-focus:visible',
          tooltipSide === 'above' ? 'bottom-full mb-1' : 'top-full mt-1',
        )}
      >
        {valueText}
      </span>
    </div>
  );
}
