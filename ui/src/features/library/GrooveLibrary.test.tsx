import { act, render, screen, within } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, describe, expect, it } from 'vitest';
import { connectEngine } from '../../bridge/engine';
import type { GrooveLibrary as Library, LibraryGroove } from '../../bridge/messages';
import { useAppStore } from '../../store/appStore';
import { FakeBridge } from '../../test/fakeBridge';
import { GrooveLibrary } from './GrooveLibrary';

function groove(id: string, overrides: Partial<LibraryGroove> = {}): LibraryGroove {
  return {
    id,
    name: id,
    style: 'Rock',
    part: 'Verse',
    bpm: 120,
    timeSignature: { numerator: 4, denominator: 4 },
    bars: 4,
    source: 'magenta',
    ...overrides,
  };
}

const library: Library = {
  grooves: [
    groove('rock-verse-1', { name: 'Rock verse 1' }),
    groove('rock-fill-1', { name: 'Rock fill 1', part: 'Fill', bars: 1 }),
    groove('blast', {
      name: 'Blast beat',
      style: 'Metal',
      part: 'Chorus',
      bpm: 210,
      source: 'own',
    }),
    groove('user-mine', { name: 'Mine', style: 'Doom', part: 'Intro', source: 'user' }),
  ],
  problems: [],
};

let disconnect: (() => void) | undefined;

afterEach(() => {
  disconnect?.();
  disconnect = undefined;
});

function renderLibrary(content: Library = library) {
  const bridge = new FakeBridge();
  disconnect = connectEngine(bridge);
  render(<GrooveLibrary />);
  act(() => {
    bridge.emitGrooveLibrary(content);
  });
  return bridge;
}

function rows() {
  return within(screen.getByRole('list', { name: 'Grooves' })).getAllByRole('listitem');
}

describe('GrooveLibrary', () => {
  it('lists every groove with its details, sorted by style and part', () => {
    renderLibrary();

    expect(screen.getByRole('heading', { name: 'Groove library' })).toBeInTheDocument();
    expect(screen.getByText('4 grooves')).toBeInTheDocument();
    expect(rows().map((row) => within(row).getAllByText(/./)[0]?.textContent)).toEqual([
      'MineMy grooves',
      'Blast beat',
      'Rock verse 1',
      'Rock fill 1',
    ]);
    expect(screen.getByText('Metal · Chorus · 210 bpm · 4/4 · 4 bars')).toBeInTheDocument();
    expect(screen.getByText('Rock · Fill · 120 bpm · 4/4 · 1 bar')).toBeInTheDocument();
  });

  it('filters by search text, style and part', async () => {
    const user = userEvent.setup();
    renderLibrary();

    await user.type(screen.getByRole('searchbox', { name: 'Search' }), 'rock');
    expect(rows()).toHaveLength(2);

    await user.selectOptions(screen.getByRole('combobox', { name: 'Part' }), 'Fill');
    expect(rows()).toHaveLength(1);
    expect(screen.getByText('1 groove')).toBeInTheDocument();

    await user.click(screen.getByRole('radio', { name: 'Metal' }));
    expect(screen.getByText('No groove matches the filters.')).toBeInTheDocument();
  });

  it('shows only My grooves when asked', async () => {
    const user = userEvent.setup();
    renderLibrary();

    await user.selectOptions(screen.getByRole('combobox', { name: 'Show' }), 'My grooves');
    expect(rows()).toHaveLength(1);
    expect(screen.getByRole('button', { name: 'Rename Mine' })).toBeInTheDocument();
  });

  it('offers rename and remove only for My grooves', () => {
    renderLibrary();
    expect(screen.getByRole('button', { name: 'Remove Mine' })).toBeInTheDocument();
    expect(screen.queryByRole('button', { name: 'Remove Blast beat' })).not.toBeInTheDocument();
    expect(screen.queryByRole('button', { name: 'Rename Rock verse 1' })).not.toBeInTheDocument();
  });

  it('shows a speaker in the preview button of every groove', () => {
    renderLibrary();

    for (const { name } of library.grooves) {
      const button = screen.getByRole('button', { name: `Preview ${name}` });
      expect(within(button).getByTestId('speaker-icon')).toBeInTheDocument();
    }
  });

  it('previews a groove and marks it while it plays', async () => {
    const user = userEvent.setup();
    const bridge = renderLibrary();

    await user.click(screen.getByRole('button', { name: 'Preview Blast beat' }));
    expect(bridge.previewedIds).toEqual(['blast']);

    act(() => {
      bridge.emitLibraryPreview({ id: 'blast' });
    });
    const button = screen.getByRole('button', { name: 'Preview Blast beat' });
    expect(button).toHaveAttribute('aria-pressed', 'true');
    expect(button).toHaveTextContent('Stop');

    await user.click(button);
    expect(bridge.stopPreviewCalls).toBe(1);
  });

  it('stops a preview with Escape', async () => {
    const user = userEvent.setup();
    const bridge = renderLibrary();
    act(() => {
      bridge.emitLibraryPreview({ id: 'blast' });
    });

    await user.keyboard('{Escape}');
    expect(bridge.stopPreviewCalls).toBe(1);

    act(() => {
      bridge.emitLibraryPreview({ id: '' });
    });
    await user.keyboard('{Escape}');
    expect(bridge.stopPreviewCalls).toBe(1);
  });

  it('uses a groove right away when nothing is unsaved', async () => {
    const user = userEvent.setup();
    const bridge = renderLibrary();

    await user.click(screen.getByRole('button', { name: 'Use Rock verse 1' }));
    expect(bridge.usedIds).toEqual(['rock-verse-1']);
  });

  it('asks before replacing unsaved changes', async () => {
    const user = userEvent.setup();
    const bridge = renderLibrary();
    act(() => {
      useAppStore.getState().patternLoaded(
        {
          name: 'Mine',
          hits: [],
          lengthInTicks: 3840,
          timeSignature: { numerator: 4, denominator: 4 },
        },
        true,
      );
    });

    await user.click(screen.getByRole('button', { name: 'Use Rock verse 1' }));
    expect(bridge.usedIds).toEqual([]);
    const confirm = screen.getByRole('group', { name: 'Unsaved changes' });
    expect(confirm).toHaveTextContent('Discard the unsaved changes and use Rock verse 1?');

    await user.click(within(confirm).getByRole('button', { name: 'Cancel' }));
    expect(screen.queryByRole('group', { name: 'Unsaved changes' })).not.toBeInTheDocument();

    await user.click(screen.getByRole('button', { name: 'Use Rock verse 1' }));
    await user.click(screen.getByRole('button', { name: 'Discard and use' }));
    expect(bridge.usedIds).toEqual(['rock-verse-1']);
  });

  it('renames a groove of My grooves', async () => {
    const user = userEvent.setup();
    const bridge = renderLibrary();

    await user.click(screen.getByRole('button', { name: 'Rename Mine' }));
    const form = screen.getByRole('form', { name: 'Rename Mine' });
    const input = within(form).getByRole('textbox', { name: 'Name' });
    await user.clear(input);
    expect(within(form).getByRole('button', { name: 'Save' })).toBeDisabled();

    await user.type(input, '  Doom intro ');
    await user.click(within(form).getByRole('button', { name: 'Save' }));
    expect(bridge.renames).toEqual([{ id: 'user-mine', name: 'Doom intro' }]);
    expect(screen.queryByRole('form', { name: 'Rename Mine' })).not.toBeInTheDocument();
  });

  it('removes a groove of My grooves after confirmation', async () => {
    const user = userEvent.setup();
    const bridge = renderLibrary();

    await user.click(screen.getByRole('button', { name: 'Remove Mine' }));
    const confirm = screen.getByRole('group', { name: 'Remove Mine' });
    expect(confirm).toHaveTextContent('Remove Mine from My grooves and delete its file?');

    await user.click(within(confirm).getByRole('button', { name: 'Remove' }));
    expect(bridge.removedIds).toEqual(['user-mine']);
  });

  it('imports MIDI files with a style and part', async () => {
    const user = userEvent.setup();
    const bridge = renderLibrary();
    bridge.importGroovesResult = {
      ok: true,
      cancelled: false,
      imported: 1,
      errors: ['bad.mid: the file is not a groove'],
    };

    await user.click(screen.getByRole('button', { name: 'Import MIDI…' }));
    const form = screen.getByRole('form', { name: 'Import MIDI grooves' });
    const style = within(form).getByRole('combobox', { name: 'Style' });
    await user.clear(style);
    expect(within(form).getByRole('button', { name: 'Choose files…' })).toBeDisabled();

    await user.type(style, 'Doom');
    await user.selectOptions(within(form).getByRole('combobox', { name: 'Part' }), 'Breakdown');
    await user.click(within(form).getByRole('button', { name: 'Choose files…' }));

    expect(bridge.importRequests).toEqual([{ style: 'Doom', part: 'Breakdown' }]);
    expect(await screen.findByText('Imported 1 groove')).toBeInTheDocument();
    expect(
      within(screen.getByRole('list', { name: 'Files not imported' })).getByText(
        'bad.mid: the file is not a groove',
      ),
    ).toBeInTheDocument();
  });

  it('shows failed actions and problems with the library', async () => {
    const user = userEvent.setup();
    const bridge = renderLibrary({
      ...library,
      problems: ['My grooves: the index is not valid JSON'],
    });
    bridge.libraryActionResult = { ok: false, error: 'the file cannot be read' };

    expect(screen.getByText('1 problem with the library')).toBeInTheDocument();

    await user.click(screen.getByRole('button', { name: 'Use Blast beat' }));
    expect(await screen.findByRole('alert')).toHaveTextContent('the file cannot be read');
  });

  it('says so when the library is empty', () => {
    renderLibrary({ grooves: [], problems: [] });
    expect(screen.getByText('The library is empty.')).toBeInTheDocument();
  });

  it('credits the Magenta dataset', () => {
    renderLibrary();
    expect(screen.getByText('About the grooves')).toBeInTheDocument();
    expect(screen.getByText(/Magenta Groove MIDI Dataset by Google LLC/)).toBeInTheDocument();
  });
});
