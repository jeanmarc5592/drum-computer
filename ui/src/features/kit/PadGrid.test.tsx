import { act, render, screen } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, describe, expect, it } from 'vitest';
import { connectEngine } from '../../bridge/engine';
import type { KitState } from '../../bridge/messages';
import { FakeBridge } from '../../test/fakeBridge';
import { PadGrid } from './PadGrid';

const kit: KitState = {
  status: 'ready',
  kitName: 'Rock Kit',
  progress: 1,
  availableNotes: [36, 38, 42],
  warnings: [],
  error: '',
};

let disconnect: (() => void) | undefined;

afterEach(() => {
  disconnect?.();
  disconnect = undefined;
});

function renderWithKit() {
  const bridge = new FakeBridge();
  disconnect = connectEngine(bridge);
  render(<PadGrid />);
  act(() => {
    bridge.emitKitState(kit);
  });
  return bridge;
}

function placePad(pad: HTMLElement) {
  pad.getBoundingClientRect = () => DOMRect.fromRect({ x: 0, y: 100, width: 100, height: 200 });
}

describe('PadGrid', () => {
  it('shows one pad per GM drum', () => {
    render(<PadGrid />);
    expect(screen.getAllByRole('button')).toHaveLength(12);
    expect(screen.getByRole('button', { name: /china/i })).toBeInTheDocument();
  });

  it('disables pads the kit has no sound for', () => {
    renderWithKit();
    expect(screen.getByRole('button', { name: /kick/i })).toBeEnabled();
    expect(screen.getByRole('button', { name: /ride/i })).toBeDisabled();
  });

  it('disables every pad without a kit', () => {
    render(<PadGrid />);
    expect(screen.getByRole('button', { name: /kick/i })).toBeDisabled();
  });

  it('plays a pad with the velocity of the click position', async () => {
    const bridge = renderWithKit();
    const snare = screen.getByRole('button', { name: /snare/i });
    placePad(snare);

    await userEvent.pointer({ keys: '[MouseLeft]', target: snare, coords: { clientY: 150 } });

    expect(bridge.padHits).toEqual([{ note: 38, velocity: 96 }]);
  });

  it('plays a pad once per click', async () => {
    const bridge = renderWithKit();
    const kick = screen.getByRole('button', { name: /kick/i });
    placePad(kick);

    await userEvent.click(kick);

    expect(bridge.padHits).toHaveLength(1);
  });

  it('plays a focused pad with Enter at velocity 100', async () => {
    const bridge = renderWithKit();
    screen.getByRole('button', { name: /hi-hat closed/i }).focus();

    await userEvent.keyboard('{Enter}');

    expect(bridge.padHits).toEqual([{ note: 42, velocity: 100 }]);
  });

  it('leaves Space to the transport (docs/PLAN_M2.md)', async () => {
    const bridge = renderWithKit();
    screen.getByRole('button', { name: /hi-hat closed/i }).focus();

    await userEvent.keyboard(' ');

    expect(bridge.padHits).toEqual([]);
  });

  it('does not play a disabled pad', async () => {
    const bridge = renderWithKit();
    await userEvent.click(screen.getByRole('button', { name: /ride/i }));
    expect(bridge.padHits).toEqual([]);
  });
});
