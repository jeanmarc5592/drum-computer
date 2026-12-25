import { act, render, screen, within } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, describe, expect, it } from 'vitest';
import { connectEngine } from '../../bridge/engine';
import type { KitState } from '../../bridge/messages';
import { noKit } from '../../store/kitSlice';
import { FakeBridge } from '../../test/fakeBridge';
import { ProjectNotice } from './ProjectNotice';

const withMissingSamples: KitState = {
  ...noKit,
  status: 'ready',
  kitName: 'Rock Kit',
  availableNotes: [36, 38],
  padSamples: [
    { note: 36, name: 'kick', status: 'missing', path: '/gone/kick.wav', error: '' },
    { note: 38, name: 'snare', status: 'ready', path: '/samples/snare.wav', error: '' },
    { note: 42, name: 'hat', status: 'missing', path: '/gone/hat.wav', error: '' },
  ],
};

let disconnect: (() => void) | undefined;

afterEach(() => {
  disconnect?.();
  disconnect = undefined;
});

function renderWith(state: KitState) {
  const bridge = new FakeBridge();
  disconnect = connectEngine(bridge);
  render(<ProjectNotice />);
  act(() => {
    bridge.emitKitState(state);
  });
  return bridge;
}

describe('ProjectNotice', () => {
  it('shows nothing when nothing is missing', () => {
    renderWith(noKit);
    expect(screen.queryByRole('alert')).not.toBeInTheDocument();
  });

  it('names each missing pad sample with its pad', () => {
    renderWith(withMissingSamples);
    const notices = screen.getAllByRole('alert');
    expect(notices).toHaveLength(2);
    expect(notices[0]).toHaveTextContent('Kick');
    expect(notices[0]).toHaveTextContent('/gone/kick.wav');
    expect(notices[1]).toHaveTextContent('Hi-hat closed');
  });

  it('finds a missing sample or brings back the kit sound', async () => {
    const bridge = renderWith(withMissingSamples);
    const [kick, hat] = screen.getAllByRole('alert');
    if (kick === undefined || hat === undefined) throw new Error('two notices expected');
    await userEvent.click(within(kick).getByRole('button', { name: 'Find sample…' }));
    await userEvent.click(within(hat).getByRole('button', { name: 'Back to kit sound' }));
    expect(bridge.choosePadSampleCalls).toEqual([36]);
    expect(bridge.clearPadSampleCalls).toEqual([42]);
  });
});
