import { render, screen } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { describe, expect, it, vi } from 'vitest';
import { TimeSignaturePicker } from './TimeSignaturePicker';

function renderPicker(onChange = vi.fn()) {
  render(
    <div>
      <TimeSignaturePicker timeSignature={{ numerator: 4, denominator: 4 }} onChange={onChange} />
      <button type="button">Elsewhere</button>
    </div>,
  );
  return onChange;
}

function getButton() {
  return screen.getByRole('button', { name: /time signature/i });
}

describe('TimeSignaturePicker', () => {
  it('shows the time signature on a closed button', () => {
    renderPicker();

    expect(getButton()).toHaveTextContent('4/4');
    expect(getButton()).toHaveAttribute('aria-expanded', 'false');
    expect(getButton()).toHaveAttribute('aria-haspopup', 'dialog');
    expect(screen.queryByRole('dialog')).not.toBeInTheDocument();
  });

  it('opens a popover with the beats per bar focused', async () => {
    const user = userEvent.setup();
    renderPicker();

    await user.click(getButton());

    expect(getButton()).toHaveAttribute('aria-expanded', 'true');
    expect(screen.getByRole('dialog', { name: 'Time signature' })).toBeInTheDocument();
    expect(screen.getByRole('combobox', { name: 'Beats per bar' })).toHaveFocus();
  });

  it('reports a new numerator or denominator', async () => {
    const user = userEvent.setup();
    const onChange = renderPicker();
    await user.click(getButton());

    await user.selectOptions(screen.getByRole('combobox', { name: 'Beats per bar' }), '7');
    await user.selectOptions(screen.getByRole('combobox', { name: 'Beat unit' }), '8');

    expect(onChange.mock.calls).toEqual([
      [{ numerator: 7, denominator: 4 }],
      [{ numerator: 4, denominator: 8 }],
    ]);
  });

  it('closes on Escape and gives the focus back to the button', async () => {
    const user = userEvent.setup();
    renderPicker();
    await user.click(getButton());

    await user.keyboard('{Escape}');

    expect(screen.queryByRole('dialog')).not.toBeInTheDocument();
    expect(getButton()).toHaveFocus();
  });

  it('closes on a click outside', async () => {
    const user = userEvent.setup();
    renderPicker();
    await user.click(getButton());

    await user.click(screen.getByText('Elsewhere'));

    expect(screen.queryByRole('dialog')).not.toBeInTheDocument();
  });

  it('closes when the button is clicked again', async () => {
    const user = userEvent.setup();
    renderPicker();
    await user.click(getButton());
    await user.click(getButton());

    expect(screen.queryByRole('dialog')).not.toBeInTheDocument();
  });

  it('closes when the focus leaves it', async () => {
    const user = userEvent.setup();
    renderPicker();
    await user.click(getButton());

    await user.tab(); // to the beat unit
    expect(screen.getByRole('dialog')).toBeInTheDocument();
    await user.tab(); // out of the popover

    expect(screen.queryByRole('dialog')).not.toBeInTheDocument();
  });
});
