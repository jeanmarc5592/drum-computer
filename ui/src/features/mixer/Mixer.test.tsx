import { act, fireEvent, render, screen, within } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, describe, expect, it } from 'vitest';
import { connectEngine, flushMixerSync } from '../../bridge/engine';
import { useAppStore } from '../../store/appStore';
import { FakeBridge } from '../../test/fakeBridge';
import { Mixer } from './Mixer';

let disconnect: (() => void) | undefined;

afterEach(() => {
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

describe('Mixer', () => {
  it('shows a strip for each kit piece and the master', async () => {
    await renderMixer();
    for (const name of [
      'Kick',
      'Snare',
      'Hi-hat',
      'Tom 1',
      'Tom 2',
      'Floor tom',
      'Crash 1',
      'Crash 2',
      'Ride',
      'China',
      'Master',
    ])
      expect(screen.getByRole('region', { name })).toBeInTheDocument();
    expect(screen.getByText('Plays: Pattern')).toBeInTheDocument();
  });

  it('mutes and solos a channel and sends the mixer', async () => {
    const bridge = await renderMixer();
    await userEvent.click(strip('Snare').getByRole('button', { name: 'Mute Snare' }));
    await userEvent.click(strip('Kick').getByRole('button', { name: 'Solo Kick' }));
    await flushMixerSync();
    expect(strip('Snare').getByRole('button', { name: 'Mute Snare' })).toHaveAttribute(
      'aria-pressed',
      'true',
    );
    expect(bridge.mixers.at(-1)?.channels[0]?.solo).toBe(true);
    expect(bridge.mixers.at(-1)?.channels[1]?.mute).toBe(true);
  });

  it('moves a fader with the keyboard and resets it with a double-click', async () => {
    await renderMixer();
    const fader = strip('Kick').getByRole('slider', { name: 'Kick level' });
    fireEvent.keyDown(fader, { key: 'ArrowUp' });
    expect(useAppStore.getState().mixer.channels[0]?.gainDb).toBe(0.5);
    fireEvent.keyDown(fader, { key: 'PageDown' });
    expect(useAppStore.getState().mixer.channels[0]?.gainDb).toBe(-5.5);
    expect(fader).toHaveAttribute('aria-valuetext', '−5.5 dB');
    fireEvent.keyDown(fader, { key: 'End' });
    expect(fader).toHaveAttribute('aria-valuetext', '−∞');
    fireEvent.keyDown(fader, { key: 'ArrowUp' });
    expect(useAppStore.getState().mixer.channels[0]?.gainDb).toBe(-60);
    fireEvent.doubleClick(fader);
    expect(useAppStore.getState().mixer.channels[0]?.gainDb).toBe(0);
  });

  it('pans a channel with its knob', async () => {
    await renderMixer();
    const pan = strip('Ride').getByRole('slider', { name: 'Ride pan' });
    fireEvent.keyDown(pan, { key: 'ArrowLeft' });
    expect(useAppStore.getState().mixer.channels[8]?.pan).toBe(-1);
    expect(pan).toHaveAttribute('aria-valuetext', 'L1');
  });

  it('switches the limiter and moves the master fader', async () => {
    const bridge = await renderMixer();
    const limiter = strip('Master').getByRole('button', { name: 'Limiter' });
    expect(limiter).toHaveAttribute('aria-pressed', 'true');
    await userEvent.click(limiter);
    fireEvent.keyDown(strip('Master').getByRole('slider', { name: 'Master level' }), {
      key: 'ArrowDown',
    });
    await flushMixerSync();
    expect(bridge.mixers.at(-1)).toMatchObject({ limiter: false, masterGainDb: -0.5 });
  });

  it('lights the meters and shows the gain reduction', async () => {
    const bridge = await renderMixer();
    act(() => {
      bridge.emitMeters({
        channels: [1, ...Array.from({ length: 9 }, () => 0)],
        master: 1,
        limiterGain: 0.5,
      });
    });
    expect(strip('Master').getByRole('meter', { name: 'Limiter gain reduction' })).toHaveAttribute(
      'aria-valuetext',
      '6.0 dB',
    );
    expect(strip('Master').getByText('−6.0 dB')).toBeInTheDocument();
  });

  it('resets the mixer', async () => {
    await renderMixer();
    fireEvent.keyDown(strip('Kick').getByRole('slider', { name: 'Kick level' }), {
      key: 'PageDown',
    });
    await userEvent.click(screen.getByRole('button', { name: 'Reset mixer' }));
    expect(useAppStore.getState().mixer.channels[0]?.gainDb).toBe(0);
  });
});
