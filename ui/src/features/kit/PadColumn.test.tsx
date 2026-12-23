import { render, screen } from '@testing-library/react';
import { describe, expect, it } from 'vitest';
import { PadColumn } from './PadColumn';

describe('PadColumn', () => {
  it('holds the kit loader and the pads', () => {
    render(<PadColumn debug={false} />);

    expect(screen.getByRole('button', { name: 'Load kit…' })).toBeInTheDocument();
    expect(screen.getByRole('heading', { name: 'Pads' })).toBeInTheDocument();
    expect(screen.getAllByRole('button', { name: /^(Kick|Snare|China)$/ })).toHaveLength(3);
  });

  it('shows the engine panel in debug builds', () => {
    render(<PadColumn debug />);
    expect(screen.getByRole('button', { name: /ping engine/i })).toBeInTheDocument();
  });

  it('hides the engine panel in release builds', () => {
    render(<PadColumn debug={false} />);
    expect(screen.queryByRole('heading', { name: 'Engine' })).not.toBeInTheDocument();
    expect(screen.queryByRole('button', { name: /ping engine/i })).not.toBeInTheDocument();
  });

  it('lays the pads out like a kit, cymbals on top and the kick at the bottom', () => {
    render(<PadColumn debug={false} />);
    const names = screen
      .getAllByRole('button')
      .map((button) => button.textContent)
      .filter((text) => /\d+$/.test(text));

    expect(names).toEqual([
      'Crash 149',
      'Crash 257',
      'China52',
      'Hi-hat open46',
      'Hi-hat closed42',
      'Ride51',
      'Tom 148',
      'Tom 245',
      'Floor tom43',
      'Snare38',
      'Kick36',
      'Hi-hat pedal44',
    ]);
  });
});
