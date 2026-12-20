import { render, screen } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, describe, expect, it } from 'vitest';
import { connectEngine } from '../../bridge/engine';
import { FakeBridge } from '../../test/fakeBridge';
import { ConnectionPanel } from './ConnectionPanel';

let disconnect: (() => void) | undefined;

afterEach(() => {
  disconnect?.();
  disconnect = undefined;
});

describe('ConnectionPanel', () => {
  it('shows that it waits for the engine', () => {
    render(<ConnectionPanel />);
    expect(screen.getByText(/waiting for engine/i)).toBeInTheDocument();
  });

  it('shows the engine versions once connected', async () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    render(<ConnectionPanel />);
    bridge.emitEngineInfo({ appVersion: '0.0.1', juceVersion: 'JUCE v9.0.7' });
    expect(await screen.findByText(/JUCE v9\.0\.7/)).toBeInTheDocument();
  });

  it('pings the engine and shows the reply', async () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    render(<ConnectionPanel />);
    await userEvent.click(screen.getByRole('button', { name: /ping engine/i }));
    expect(await screen.findByText(/pong/)).toBeInTheDocument();
    expect(bridge.pingMessages).toHaveLength(1);
  });

  it('shows a failed ping', async () => {
    const bridge = new FakeBridge();
    bridge.pingResult = { ok: false, error: 'too long' };
    disconnect = connectEngine(bridge);
    render(<ConnectionPanel />);
    await userEvent.click(screen.getByRole('button', { name: /ping engine/i }));
    expect(await screen.findByRole('alert')).toHaveTextContent('too long');
  });
});
