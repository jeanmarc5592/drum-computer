import { render, screen } from '@testing-library/react';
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

describe('the Mixer tab', () => {
  it('folds the library into a rail that unfolds and folds again', async () => {
    const bridge = new FakeBridge();
    disconnect = connectEngine(bridge);
    render(<App />);
    await userEvent.click(screen.getByRole('tab', { name: 'Mixer' }));

    expect(screen.getByRole('region', { name: 'Master' })).toBeInTheDocument();
    expect(screen.queryByRole('complementary', { name: 'Groove library' })).not.toBeInTheDocument();
    expect(screen.queryByRole('complementary', { name: 'Pads' })).not.toBeInTheDocument();

    await userEvent.click(screen.getByRole('button', { name: 'Show the groove library' }));
    expect(screen.getByRole('complementary', { name: 'Groove library' })).toBeInTheDocument();
    await userEvent.click(screen.getByRole('button', { name: 'Fold library' }));
    expect(screen.getByRole('navigation', { name: 'Groove library, folded' })).toBeInTheDocument();

    await userEvent.click(screen.getByRole('tab', { name: 'Editor' }));
    expect(screen.getByRole('complementary', { name: 'Groove library' })).toBeInTheDocument();
    expect(screen.queryByRole('button', { name: 'Fold library' })).not.toBeInTheDocument();
  });
});
