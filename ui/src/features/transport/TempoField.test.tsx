import { fireEvent, render, screen } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { useState } from 'react';
import { describe, expect, it, vi } from 'vitest';
import { TempoField } from './TempoField';

interface HarnessProps {
  initial?: number;
  onChange?: (bpm: number) => void;
  onInvalid?: (message: string) => void;
}

/** Confirms every change at once, like the engine. */
function Harness({ initial = 120, onChange, onInvalid = () => undefined }: HarnessProps) {
  const [bpm, setBpm] = useState(initial);
  return (
    <TempoField
      bpm={bpm}
      onChange={(next) => {
        setBpm(next);
        onChange?.(next);
      }}
      onInvalid={onInvalid}
    />
  );
}

function getTempo() {
  return screen.getByRole('spinbutton', { name: 'Tempo' });
}

describe('TempoField', () => {
  it('shows the tempo with one decimal', () => {
    render(<Harness initial={97} />);
    expect(getTempo()).toHaveDisplayValue('97.0');
    expect(getTempo()).toHaveAttribute('aria-valuenow', '97');
    expect(getTempo()).toHaveAttribute('aria-valuetext', '97.0 BPM');
  });

  it('takes a typed tempo on Enter', async () => {
    const user = userEvent.setup();
    const onChange = vi.fn();
    render(<Harness onChange={onChange} />);

    await user.click(getTempo());
    expect(getTempo()).toHaveFocus();
    await user.clear(getTempo());
    await user.type(getTempo(), '142.5{Enter}');

    expect(onChange).toHaveBeenCalledExactlyOnceWith(142.5);
    expect(getTempo()).toHaveDisplayValue('142.5');
  });

  it('takes a typed tempo when the field loses the focus', async () => {
    const user = userEvent.setup();
    const onChange = vi.fn();
    render(<Harness onChange={onChange} />);

    await user.click(getTempo());
    await user.clear(getTempo());
    await user.type(getTempo(), '90');
    await user.tab();

    expect(onChange).toHaveBeenCalledExactlyOnceWith(90);
  });

  it('rejects a tempo out of range and shows the confirmed one again', async () => {
    const user = userEvent.setup();
    const onChange = vi.fn();
    const onInvalid = vi.fn();
    render(<Harness onChange={onChange} onInvalid={onInvalid} />);

    await user.click(getTempo());
    await user.clear(getTempo());
    await user.type(getTempo(), '400{Enter}');

    expect(onChange).not.toHaveBeenCalled();
    expect(onInvalid).toHaveBeenCalledExactlyOnceWith('The tempo must be between 20 and 300 BPM');
    expect(getTempo()).toHaveDisplayValue('120.0');
  });

  it('takes a decimal comma as a point', async () => {
    const user = userEvent.setup();
    const onChange = vi.fn();
    render(<Harness onChange={onChange} />);

    await user.click(getTempo());
    await user.clear(getTempo());
    await user.type(getTempo(), '98,5{Enter}');

    expect(onChange).toHaveBeenCalledExactlyOnceWith(98.5);
  });

  it('drops a typed tempo on Escape', async () => {
    const user = userEvent.setup();
    const onChange = vi.fn();
    render(<Harness onChange={onChange} />);

    await user.click(getTempo());
    await user.clear(getTempo());
    await user.type(getTempo(), '99{Escape}');
    await user.tab();

    expect(onChange).not.toHaveBeenCalled();
    expect(getTempo()).toHaveDisplayValue('120.0');
  });

  it('steps with the arrow keys, in tenths with Shift, and by ten with Page Up and Down', async () => {
    const user = userEvent.setup();
    render(<Harness initial={120} />);
    getTempo().focus();

    await user.keyboard('{ArrowUp}');
    expect(getTempo()).toHaveDisplayValue('121.0');
    await user.keyboard('{ArrowDown}{ArrowDown}');
    expect(getTempo()).toHaveDisplayValue('119.0');
    await user.keyboard('{Shift>}{ArrowUp}{/Shift}');
    expect(getTempo()).toHaveDisplayValue('119.1');
    await user.keyboard('{PageUp}');
    expect(getTempo()).toHaveDisplayValue('129.1');
    await user.keyboard('{PageDown}{PageDown}');
    expect(getTempo()).toHaveDisplayValue('109.1');
  });

  it('keeps steps within the limits', async () => {
    const user = userEvent.setup();
    const onChange = vi.fn();
    render(<Harness initial={295} onChange={onChange} />);
    getTempo().focus();

    await user.keyboard('{PageUp}{ArrowUp}');
    expect(getTempo()).toHaveDisplayValue('300.0');
    expect(onChange).toHaveBeenCalledExactlyOnceWith(300);
  });

  it('keeps its own value while steps come faster than the engine confirms them', () => {
    const onChange = vi.fn();
    render(<TempoField bpm={120} onChange={onChange} onInvalid={() => undefined} />);

    fireEvent.keyDown(getTempo(), { key: 'ArrowUp' });
    fireEvent.keyDown(getTempo(), { key: 'ArrowUp' });

    expect(onChange).toHaveBeenLastCalledWith(122);
    expect(getTempo()).toHaveDisplayValue('122.0');
  });

  it('follows a vertical drag, one BPM per 4 pixels', () => {
    const onChange = vi.fn();
    render(<Harness initial={120} onChange={onChange} />);
    const tempo = getTempo();
    tempo.setPointerCapture = () => undefined;
    tempo.releasePointerCapture = () => undefined;

    fireEvent.pointerDown(tempo, { pointerId: 1, button: 0, clientY: 200 });
    fireEvent.pointerMove(tempo, { pointerId: 1, clientY: 160 });
    expect(tempo).toHaveDisplayValue('130.0');
    fireEvent.pointerMove(tempo, { pointerId: 1, clientY: 220 });
    expect(tempo).toHaveDisplayValue('115.0');
    fireEvent.pointerUp(tempo, { pointerId: 1, clientY: 220 });

    expect(onChange).toHaveBeenLastCalledWith(115);
    expect(tempo).not.toHaveFocus();
  });

  it('focuses the field for typing on a click without a drag', () => {
    render(<Harness />);
    const tempo = getTempo();
    tempo.setPointerCapture = () => undefined;
    tempo.releasePointerCapture = () => undefined;

    fireEvent.pointerDown(tempo, { pointerId: 1, button: 0, clientY: 200 });
    fireEvent.pointerMove(tempo, { pointerId: 1, clientY: 199 });
    fireEvent.pointerUp(tempo, { pointerId: 1, clientY: 199 });

    expect(tempo).toHaveFocus();
    expect(tempo).toHaveDisplayValue('120.0');
  });
});
