import { act, render, screen } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, describe, expect, it } from 'vitest';
import { connectEngine } from '../../bridge/engine';
import type { KitState } from '../../bridge/messages';
import { FakeBridge } from '../../test/fakeBridge';
import { KitPanel } from './KitPanel';

const ready: KitState = {
  status: 'ready',
  kitName: 'Rock Kit',
  progress: 1,
  availableNotes: [36, 38],
  warnings: [],
  error: '',
  padSamples: [],
};

let disconnect: (() => void) | undefined;

afterEach(() => {
  disconnect?.();
  disconnect = undefined;
});

function renderConnected(bridge = new FakeBridge()) {
  disconnect = connectEngine(bridge);
  render(<KitPanel />);
  return bridge;
}

function emit(bridge: FakeBridge, state: KitState) {
  act(() => {
    bridge.emitKitState(state);
  });
}

describe('KitPanel', () => {
  it('says that no kit is loaded yet', () => {
    render(<KitPanel />);
    expect(screen.getByText(/no kit loaded/i)).toBeInTheDocument();
  });

  it('opens the kit dialog', async () => {
    const bridge = renderConnected();
    await userEvent.click(screen.getByRole('button', { name: /load kit/i }));
    expect(bridge.chooseKitCalls).toBe(1);
  });

  it('opens the audio settings', async () => {
    const bridge = renderConnected();
    await userEvent.click(screen.getByRole('button', { name: /audio settings/i }));
    expect(bridge.openAudioSettingsCalls).toBe(1);
  });

  it('shows the loading progress', () => {
    const bridge = renderConnected();
    emit(bridge, { ...ready, status: 'loading', progress: 0.42 });
    expect(screen.getByText(/loading rock kit/i)).toBeInTheDocument();
    expect(screen.getByRole('progressbar', { name: /loading rock kit/i })).toHaveAttribute(
      'aria-valuenow',
      '42',
    );
  });

  it('shows the loaded kit', () => {
    const bridge = renderConnected();
    emit(bridge, ready);
    expect(screen.getByText('Rock Kit')).toBeInTheDocument();
    expect(screen.queryByRole('progressbar')).not.toBeInTheDocument();
    expect(screen.queryByText(/warning/i)).not.toBeInTheDocument();
  });

  it('shows why a kit failed to load', () => {
    const bridge = renderConnected();
    emit(bridge, { ...ready, status: 'error', error: 'the kit has no playable regions' });
    expect(screen.getByRole('alert')).toHaveTextContent('the kit has no playable regions');
  });

  it('lists the warnings of the kit', async () => {
    const bridge = renderConnected();
    emit(bridge, {
      ...ready,
      warnings: ['kit.sfz:3: unsupported opcode', 'kit.sfz:9: missing sample'],
    });
    await userEvent.click(screen.getByText(/2 warnings/i));
    expect(screen.getByRole('list')).toHaveTextContent('kit.sfz:9: missing sample');
  });

  it('shows a failed action', async () => {
    const bridge = new FakeBridge();
    bridge.chooseKitResult = { ok: false, error: 'a file dialog is already open' };
    renderConnected(bridge);
    await userEvent.click(screen.getByRole('button', { name: /load kit/i }));
    expect(await screen.findByRole('alert')).toHaveTextContent('a file dialog is already open');
  });
});
