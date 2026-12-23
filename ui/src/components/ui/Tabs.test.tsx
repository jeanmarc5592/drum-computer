import { render, screen } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { describe, expect, it } from 'vitest';
import { Tabs } from './Tabs';

const threeTabs = [
  { id: 'editor', label: 'Editor', content: <p>Editor content</p> },
  { id: 'arranger', label: 'Arranger', content: <p>Arranger content</p> },
  { id: 'mixer', label: 'Mixer', content: <p>Mixer content</p> },
];

describe('Tabs', () => {
  it('shows a named tab list with the first tab selected and its panel', () => {
    render(<Tabs label="Work area" tabs={threeTabs} />);

    expect(screen.getByRole('tablist', { name: 'Work area' })).toBeInTheDocument();
    expect(screen.getAllByRole('tab')).toHaveLength(3);
    const editor = screen.getByRole('tab', { name: 'Editor' });
    expect(editor).toHaveAttribute('aria-selected', 'true');
    expect(screen.getByRole('tab', { name: 'Arranger' })).toHaveAttribute('aria-selected', 'false');

    const panel = screen.getByRole('tabpanel', { name: 'Editor' });
    expect(panel).toHaveTextContent('Editor content');
    expect(editor).toHaveAttribute('aria-controls', panel.id);
    expect(screen.queryByText('Arranger content')).not.toBeInTheDocument();
  });

  it('works with a single tab', () => {
    render(<Tabs label="Work area" tabs={threeTabs.slice(0, 1)} />);

    expect(screen.getByRole('tab', { name: 'Editor' })).toHaveAttribute('aria-selected', 'true');
    expect(screen.getByRole('tabpanel', { name: 'Editor' })).toHaveTextContent('Editor content');
  });

  it('lets the parent decide the selected tab', async () => {
    const user = userEvent.setup();
    const selected: string[] = [];
    const { rerender } = render(
      <Tabs
        label="Work area"
        tabs={threeTabs}
        selectedId="arranger"
        onSelect={(id) => selected.push(id)}
      />,
    );
    expect(screen.getByRole('tab', { name: 'Arranger' })).toHaveAttribute('aria-selected', 'true');

    await user.click(screen.getByRole('tab', { name: 'Mixer' }));
    expect(selected).toEqual(['mixer']);
    // Until the parent follows, the tab it chose stays selected.
    expect(screen.getByRole('tab', { name: 'Arranger' })).toHaveAttribute('aria-selected', 'true');

    rerender(
      <Tabs label="Work area" tabs={threeTabs} selectedId="mixer" onSelect={() => undefined} />,
    );
    expect(screen.getByRole('tabpanel', { name: 'Mixer' })).toHaveTextContent('Mixer content');
  });

  it('selects a tab on click', async () => {
    const user = userEvent.setup();
    render(<Tabs label="Work area" tabs={threeTabs} />);

    await user.click(screen.getByRole('tab', { name: 'Mixer' }));

    expect(screen.getByRole('tab', { name: 'Mixer' })).toHaveAttribute('aria-selected', 'true');
    expect(screen.getByRole('tabpanel', { name: 'Mixer' })).toHaveTextContent('Mixer content');
    expect(screen.queryByText('Editor content')).not.toBeInTheDocument();
  });

  it('keeps only the selected tab in the tab order', async () => {
    const user = userEvent.setup();
    render(<Tabs label="Work area" tabs={threeTabs} />);

    expect(screen.getByRole('tab', { name: 'Editor' })).toHaveAttribute('tabindex', '0');
    expect(screen.getByRole('tab', { name: 'Arranger' })).toHaveAttribute('tabindex', '-1');

    await user.tab();
    expect(screen.getByRole('tab', { name: 'Editor' })).toHaveFocus();
    await user.tab();
    expect(screen.getByRole('tabpanel', { name: 'Editor' })).toHaveFocus();
  });

  it('moves between tabs with the arrow keys, Home and End', async () => {
    const user = userEvent.setup();
    render(<Tabs label="Work area" tabs={threeTabs} />);
    screen.getByRole('tab', { name: 'Editor' }).focus();

    await user.keyboard('{ArrowRight}');
    expect(screen.getByRole('tab', { name: 'Arranger' })).toHaveFocus();
    expect(screen.getByRole('tab', { name: 'Arranger' })).toHaveAttribute('aria-selected', 'true');

    await user.keyboard('{ArrowRight}{ArrowRight}');
    expect(screen.getByRole('tab', { name: 'Editor' })).toHaveFocus(); // wraps around

    await user.keyboard('{ArrowLeft}');
    expect(screen.getByRole('tab', { name: 'Mixer' })).toHaveFocus();

    await user.keyboard('{Home}');
    expect(screen.getByRole('tab', { name: 'Editor' })).toHaveAttribute('aria-selected', 'true');
    await user.keyboard('{End}');
    expect(screen.getByRole('tab', { name: 'Mixer' })).toHaveAttribute('aria-selected', 'true');
    expect(screen.getByRole('tabpanel', { name: 'Mixer' })).toHaveTextContent('Mixer content');
  });
});
