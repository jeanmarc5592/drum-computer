import { render, screen, within } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, describe, expect, it } from 'vitest';
import { App } from './App';
import { connectEngine } from './bridge/engine';
import { FakeBridge } from './test/fakeBridge';

let disconnect: (() => void) | undefined;

afterEach(() => {
  disconnect?.();
  disconnect = undefined;
});

describe.each(['Editor', 'Arranger', 'Mixer'])('the audio settings in the %s tab', (tab) => {
  async function renderTab() {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    render(<App />);
    await userEvent.click(screen.getByRole('tab', { name: tab }));
    return bridge;
  }

  it('open from the one button in the top bar', async () => {
    const bridge = await renderTab();
    const button = screen.getByRole('button', { name: /audio settings/i });
    expect(screen.getByRole('banner')).toContainElement(button);
    await userEvent.click(button);
    expect(bridge.openAudioSettingsCalls).toBe(1);
  });

  it('show in the top bar why they could not be opened', async () => {
    const bridge = await renderTab();
    bridge.openAudioSettingsError = new Error('connection lost');
    await userEvent.click(screen.getByRole('button', { name: /audio settings/i }));
    const topBar = within(screen.getByRole('banner'));
    expect(await topBar.findByRole('alert')).toHaveTextContent('connection lost');
  });
});
