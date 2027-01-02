import { fireEvent, render, screen } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { useState } from 'react';
import { describe, expect, it, vi } from 'vitest';
import { Knob } from './Knob';

const formatPercent = (value: number) => `${String(value)} %`;

interface HarnessProps {
  initial?: number;
  min?: number;
  max?: number;
  step?: number;
  onChange?: (value: number) => void;
}

/** Holds the value like the engine does, so the knob always gets the confirmed value back. */
function Harness({ initial = 50, min = 0, max = 100, step, onChange }: HarnessProps) {
  const [value, setValue] = useState(initial);
  return (
    <Knob
      label="Groove volume"
      value={value}
      min={min}
      max={max}
      {...(step !== undefined && { step })}
      defaultValue={80}
      formatValue={formatPercent}
      onChange={(next) => {
        setValue(next);
        onChange?.(next);
      }}
    />
  );
}

function getKnob() {
  return screen.getByRole('slider', { name: 'Groove volume' });
}

function stubPointerCapture(element: HTMLElement) {
  element.setPointerCapture = () => undefined;
  element.releasePointerCapture = () => undefined;
}

describe('Knob', () => {
  it('is a slider with its label and ARIA values', () => {
    render(<Harness initial={72} />);

    const knob = getKnob();
    expect(knob).toHaveAttribute('aria-valuemin', '0');
    expect(knob).toHaveAttribute('aria-valuemax', '100');
    expect(knob).toHaveAttribute('aria-valuenow', '72');
    expect(knob).toHaveAttribute('aria-valuetext', '72 %');
    expect(knob).toHaveAttribute('tabindex', '0');
  });

  it('formats the value text with the given function', () => {
    render(
      <Knob
        label="Humanize timing"
        value={8}
        min={0}
        max={20}
        defaultValue={0}
        formatValue={(value) => `±${String(value)} ms`}
        onChange={() => undefined}
      />,
    );

    expect(screen.getByRole('slider', { name: 'Humanize timing' })).toHaveAttribute(
      'aria-valuetext',
      '±8 ms',
    );
  });

  it('can show a shorter caption and keep its full name', () => {
    render(
      <Knob
        label="Metronome volume"
        caption="Click"
        value={100}
        min={0}
        max={100}
        defaultValue={100}
        formatValue={formatPercent}
        onChange={() => undefined}
      />,
    );

    expect(screen.getByRole('slider', { name: 'Metronome volume' })).toBeInTheDocument();
    expect(screen.getByText('Click')).toBeVisible();
  });

  it('steps with the arrow keys', async () => {
    const user = userEvent.setup();
    render(<Harness initial={50} />);
    getKnob().focus();

    await user.keyboard('{ArrowUp}');
    expect(getKnob()).toHaveAttribute('aria-valuenow', '51');
    await user.keyboard('{ArrowRight}');
    expect(getKnob()).toHaveAttribute('aria-valuenow', '52');
    await user.keyboard('{ArrowDown}{ArrowDown}{ArrowLeft}');
    expect(getKnob()).toHaveAttribute('aria-valuenow', '49');
  });

  it('takes big steps with Page Up and Page Down', async () => {
    const user = userEvent.setup();
    render(<Harness initial={50} />);
    getKnob().focus();

    await user.keyboard('{PageUp}');
    expect(getKnob()).toHaveAttribute('aria-valuenow', '60');
    await user.keyboard('{PageDown}{PageDown}');
    expect(getKnob()).toHaveAttribute('aria-valuenow', '40');
  });

  it('jumps to the limits with Home and End', async () => {
    const user = userEvent.setup();
    render(<Harness initial={50} />);
    getKnob().focus();

    await user.keyboard('{End}');
    expect(getKnob()).toHaveAttribute('aria-valuenow', '100');
    await user.keyboard('{Home}');
    expect(getKnob()).toHaveAttribute('aria-valuenow', '0');
  });

  it('stays within its limits and reports no change there', async () => {
    const user = userEvent.setup();
    const onChange = vi.fn();
    render(<Harness initial={99} onChange={onChange} />);
    getKnob().focus();

    await user.keyboard('{PageUp}');
    expect(getKnob()).toHaveAttribute('aria-valuenow', '100');
    await user.keyboard('{ArrowUp}{End}');
    expect(onChange).toHaveBeenCalledTimes(1);
    expect(onChange).toHaveBeenCalledWith(100);
  });

  it('keeps its own value until it loses the focus, so fast key presses add up', () => {
    const onChange = vi.fn();
    const { rerender } = render(
      <Knob
        label="Groove volume"
        value={50}
        min={0}
        max={100}
        defaultValue={80}
        formatValue={formatPercent}
        onChange={onChange}
      />,
    );
    const knob = getKnob();

    fireEvent.keyDown(knob, { key: 'ArrowUp' });
    fireEvent.keyDown(knob, { key: 'ArrowUp' });
    expect(onChange).toHaveBeenLastCalledWith(52);
    expect(knob).toHaveAttribute('aria-valuenow', '52');

    fireEvent.blur(knob);
    rerender(
      <Knob
        label="Groove volume"
        value={30}
        min={0}
        max={100}
        defaultValue={80}
        formatValue={formatPercent}
        onChange={onChange}
      />,
    );
    expect(knob).toHaveAttribute('aria-valuenow', '30');
  });

  it('follows a vertical drag: up raises, down lowers the value', () => {
    render(<Harness initial={50} />);
    const knob = getKnob();
    stubPointerCapture(knob);

    fireEvent.pointerDown(knob, { pointerId: 1, button: 0, clientY: 300 });
    fireEvent.pointerMove(knob, { pointerId: 1, clientY: 260 }); // 40px up: a fifth of the range
    expect(knob).toHaveAttribute('aria-valuenow', '70');
    fireEvent.pointerMove(knob, { pointerId: 1, clientY: 340 }); // 80px down from there
    expect(knob).toHaveAttribute('aria-valuenow', '30');
    fireEvent.pointerUp(knob, { pointerId: 1, clientY: 340 });

    fireEvent.pointerMove(knob, { pointerId: 1, clientY: 100 }); // no button held
    expect(knob).toHaveAttribute('aria-valuenow', '30');
  });

  it('selects no text in the window while it is dragged', () => {
    render(
      <>
        <Harness />
        <p>Groove library</p>
      </>,
    );
    const knob = getKnob();
    stubPointerCapture(knob);
    /** What the browser asks when a drag reaches text; false means it must not select it. */
    const maySelect = () =>
      fireEvent(
        screen.getByText('Groove library'),
        new Event('selectstart', { bubbles: true, cancelable: true }),
      );

    expect(maySelect()).toBe(true);
    for (const end of ['pointerUp', 'pointerCancel'] as const) {
      fireEvent.pointerDown(knob, { pointerId: 1, button: 0, clientY: 300 });
      fireEvent.pointerMove(knob, { pointerId: 1, clientY: 340 });
      expect(maySelect()).toBe(false);
      fireEvent[end](knob, { pointerId: 1, clientY: 340 });
      expect(maySelect()).toBe(true);
    }
  });

  it('drags in fine steps while Shift is held', () => {
    render(<Harness initial={50} />);
    const knob = getKnob();
    stubPointerCapture(knob);

    fireEvent.pointerDown(knob, { pointerId: 1, button: 0, clientY: 300 });
    fireEvent.pointerMove(knob, { pointerId: 1, clientY: 260, shiftKey: true });
    expect(knob).toHaveAttribute('aria-valuenow', '52');
    fireEvent.pointerMove(knob, { pointerId: 1, clientY: 240 }); // Shift released: coarse again
    expect(knob).toHaveAttribute('aria-valuenow', '62');
    fireEvent.pointerUp(knob, { pointerId: 1, clientY: 240 });
  });

  it('clamps a drag to the limits', () => {
    render(<Harness initial={90} />);
    const knob = getKnob();
    stubPointerCapture(knob);

    fireEvent.pointerDown(knob, { pointerId: 1, button: 0, clientY: 300 });
    fireEvent.pointerMove(knob, { pointerId: 1, clientY: 0 });
    expect(knob).toHaveAttribute('aria-valuenow', '100');
    // The overshoot is dropped: 140px back down from the top lowers 100 by 70.
    fireEvent.pointerMove(knob, { pointerId: 1, clientY: 140 });
    expect(knob).toHaveAttribute('aria-valuenow', '30');
    fireEvent.pointerUp(knob, { pointerId: 1, clientY: 140 });
  });

  it('steps with the mouse wheel and keeps the page from scrolling', () => {
    render(<Harness initial={50} />);
    const knob = getKnob();

    expect(fireEvent.wheel(knob, { deltaY: -100 })).toBe(false);
    expect(knob).toHaveAttribute('aria-valuenow', '51');
    fireEvent.wheel(knob, { deltaY: 100 });
    fireEvent.wheel(knob, { deltaY: 100 });
    expect(knob).toHaveAttribute('aria-valuenow', '49');
  });

  it('resets to its default value on double-click', async () => {
    const user = userEvent.setup();
    const onChange = vi.fn();
    render(<Harness initial={20} onChange={onChange} />);
    stubPointerCapture(getKnob());

    await user.dblClick(getKnob());

    expect(getKnob()).toHaveAttribute('aria-valuenow', '80');
    expect(onChange).toHaveBeenLastCalledWith(80);
  });

  it('snaps to its step size', async () => {
    const user = userEvent.setup();
    render(<Harness initial={0} min={0} max={1} step={0.05} />);
    getKnob().focus();

    await user.keyboard('{ArrowUp}{ArrowUp}{ArrowUp}');
    expect(getKnob()).toHaveAttribute('aria-valuenow', '0.15');
    await user.keyboard('{PageUp}');
    expect(getKnob()).toHaveAttribute('aria-valuenow', '0.65');
  });
});
