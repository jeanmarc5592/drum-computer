import { render, screen, within } from '@testing-library/react';
import { describe, expect, it } from 'vitest';
import { AppShell } from './AppShell';

describe('AppShell', () => {
  it('places the top bar, library, work area and pads in their landmarks', () => {
    render(
      <AppShell
        topBar={<p>Top bar content</p>}
        library={<p>Library content</p>}
        pads={<p>Pads content</p>}
      >
        <p>Work area content</p>
      </AppShell>,
    );

    expect(within(screen.getByRole('banner')).getByText('Top bar content')).toBeInTheDocument();
    expect(
      within(screen.getByRole('complementary', { name: 'Groove library' })).getByText(
        'Library content',
      ),
    ).toBeInTheDocument();
    expect(within(screen.getByRole('main')).getByText('Work area content')).toBeInTheDocument();
    expect(
      within(screen.getByRole('complementary', { name: 'Pads' })).getByText('Pads content'),
    ).toBeInTheDocument();
  });

  it('leaves out the pads column when there are no pads', () => {
    render(
      <AppShell topBar={<p>Top bar</p>} library={<p>Library</p>}>
        <p>Work area</p>
      </AppShell>,
    );
    expect(screen.queryByRole('complementary', { name: 'Pads' })).not.toBeInTheDocument();
  });
});
