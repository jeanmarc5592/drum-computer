import { act, render, screen, within } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, describe, expect, it } from 'vitest';
import { connectEngine } from '../../bridge/engine';
import { useAppStore } from '../../store/appStore';
import { noKit } from '../../store/kitSlice';
import { FakeBridge } from '../../test/fakeBridge';
import { Mixer } from './Mixer';

let disconnect: (() => void) | undefined;

afterEach(() => {
  useAppStore.getState().padNamesReplaced({});
  disconnect?.();
  disconnect = undefined;
});

async function renderMixer() {
  const bridge = new FakeBridge();
  disconnect = connectEngine(bridge);
  render(<Mixer />);
  await expect.poll(() => bridge.mixers.length).toBe(1);
  return bridge;
}

function strip(name: string) {
  return within(screen.getByRole('region', { name }));
}

describe('channel names', () => {
  it('names a channel after its pad sample or the pad name the user gave', async () => {
    const bridge = await renderMixer();
    act(() => {
      bridge.emitKitState({
        ...noKit,
        padSamples: [
          { note: 36, name: 'big kick', status: 'ready', path: '/s/big kick.wav', error: '' },
        ],
      });
      useAppStore.getState().padRenamed(38, 'Ludwig snare');
    });
    expect(strip('big kick').getByRole('heading', { name: 'big kick' })).toBeInTheDocument();
    expect(
      strip('Ludwig snare').getByRole('button', { name: 'Mute Ludwig snare' }),
    ).toBeInTheDocument();
  });

  it('names the hi-hat channel after the closed hi-hat only', async () => {
    await renderMixer();
    act(() => {
      useAppStore.getState().padRenamed(46, 'Open hats');
    });
    expect(screen.getByRole('region', { name: 'Hi-hat' })).toBeInTheDocument();
    act(() => {
      useAppStore.getState().padRenamed(42, 'Zildjian hats');
    });
    expect(screen.getByRole('region', { name: 'Zildjian hats' })).toBeInTheDocument();
  });

  it('renames a channel and its pad from the channel menu', async () => {
    await renderMixer();
    await userEvent.click(strip('Tom 1').getByRole('button', { name: 'Channel options' }));
    expect(screen.getByRole('menu', { name: 'Tom 1 channel' })).toBeInTheDocument();
    await userEvent.click(screen.getByRole('menuitem', { name: 'Rename…' }));
    const field = screen.getByRole('textbox', { name: 'Name' });
    expect(field).toHaveValue('Tom 1');
    await userEvent.clear(field);
    await userEvent.type(field, 'Rack tom{Enter}');
    expect(useAppStore.getState().padNames).toEqual({ 48: 'Rack tom' });
    expect(screen.getByRole('region', { name: 'Rack tom' })).toBeInTheDocument();
  });

  it('renames the closed hi-hat from the hi-hat channel', async () => {
    await renderMixer();
    await userEvent.click(strip('Hi-hat').getByRole('button', { name: 'Channel options' }));
    await userEvent.click(screen.getByRole('menuitem', { name: 'Rename…' }));
    const field = screen.getByRole('textbox', { name: 'Name' });
    expect(field).toHaveValue('Hi-hat');
    await userEvent.clear(field);
    await userEvent.type(field, 'Hats{Enter}');
    expect(useAppStore.getState().padNames).toEqual({ 42: 'Hats' });
  });

  it('has no channel menu on the master', async () => {
    await renderMixer();
    expect(
      strip('Master').queryByRole('button', { name: 'Channel options' }),
    ).not.toBeInTheDocument();
  });
});
