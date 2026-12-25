import { act, render, screen, within } from '@testing-library/react';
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
  padSamples: [],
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
    // Each pad has a sound menu button next to it (docs/PLAN_M7.md), so count the pads alone.
    expect(screen.getAllByRole('group')).toHaveLength(12);
    expect(screen.getAllByRole('button', { name: /^(?!Sound options$)/ })).toHaveLength(12);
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

  it('lights a pad with the hits the engine played, brighter for louder hits', () => {
    const bridge = renderWithKit();
    act(() => {
      bridge.emitPlayhead({
        playing: true,
        countingIn: false,
        bar: 0,
        beat: 0,
        tick: 0,
        hits: [
          { note: 36, velocity: 127 },
          { note: 42, velocity: 20 },
        ],
      });
    });

    const light = (name: RegExp) =>
      within(screen.getByRole('button', { name })).getByTestId('pad-light');
    expect(light(/^Kick/)).toHaveAttribute('data-lit', 'true');
    expect(light(/^Snare/)).not.toHaveAttribute('data-lit');
    expect(Number(light(/^Kick/).style.opacity)).toBeGreaterThan(
      Number(light(/^Hi-hat closed/).style.opacity),
    );
  });

  it('lights a pad when it is clicked', async () => {
    renderWithKit();
    const pad = screen.getByRole('button', { name: /^Snare/ });
    placePad(pad);
    await userEvent.click(pad);
    expect(within(pad).getByTestId('pad-light')).toHaveAttribute('data-lit', 'true');
  });
});
