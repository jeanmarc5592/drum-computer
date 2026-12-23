import { act, fireEvent, render, screen, within } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, describe, expect, it, vi } from 'vitest';
import { App } from '../../App';
import { connectEngine } from '../../bridge/engine';
import type { LibraryGroove, Pattern } from '../../bridge/messages';
import { useAppStore } from '../../store/appStore';
import { FakeBridge } from '../../test/fakeBridge';

function pattern(name: string, bars = 4): Pattern {
  return {
    name,
    hits: [{ tick: 0, note: 36, velocity: 100 }],
    lengthInTicks: bars * 3840,
    timeSignature: { numerator: 4, denominator: 4 },
  };
}

function libraryGroove(id: string, name: string, part: string, bars: number): LibraryGroove {
  return {
    id,
    name,
    style: 'Metal',
    part,
    bpm: 120,
    timeSignature: { numerator: 4, denominator: 4 },
    bars,
    source: 'own',
  };
}

const gallop = libraryGroove('gallop', 'Gallop verse', 'Verse', 4);
const tomRun = libraryGroove('tom-run', 'Tom run', 'Fill', 1);

let disconnect: (() => void) | undefined;

afterEach(() => {
  disconnect?.();
  disconnect = undefined;
  vi.restoreAllMocks();
});

async function renderApp() {
  const bridge = new FakeBridge();
  bridge.libraryPatterns = { gallop: pattern('Gallop verse'), 'tom-run': pattern('Tom run', 1) };
  disconnect = connectEngine(bridge);
  render(<App />);
  act(() => {
    useAppStore.getState().grooveLibraryReceived({ grooves: [gallop, tomRun], problems: [] });
  });
  await expect.poll(() => bridge.playSources.length).toBe(1);
  return bridge;
}

function clips() {
  return useAppStore
    .getState()
    .song.clips.map((clip) => [clip.groove.name, clip.startBar, clip.lengthBars]);
}

describe('the arranger in the app', () => {
  it('plays the song in the Arranger tab and the pattern in the Editor tab', async () => {
    const user = userEvent.setup();
    const bridge = await renderApp();

    expect(screen.getByRole('complementary', { name: 'Pads' })).toBeInTheDocument();
    await user.click(screen.getByRole('tab', { name: 'Arranger' }));
    expect(screen.getByRole('region', { name: 'Arranger' })).toBeInTheDocument();
    // The arranger uses the pads column's room for the timeline (docs/BRAND.md).
    expect(screen.queryByRole('complementary', { name: 'Pads' })).not.toBeInTheDocument();
    await user.click(screen.getByRole('tab', { name: 'Editor' }));
    expect(bridge.playSources).toEqual(['pattern', 'song', 'pattern']);
  });

  it('adds library grooves to the song with "Add to song"', async () => {
    const user = userEvent.setup();
    await renderApp();
    expect(screen.getByRole('button', { name: 'Use Gallop verse' })).toBeInTheDocument();

    await user.click(screen.getByRole('tab', { name: 'Arranger' }));
    await user.click(screen.getByRole('button', { name: 'Add Gallop verse to the song' }));

    await expect.poll(clips).toEqual([['Gallop verse', 0, 4]]);
    expect(screen.getByRole('option', { name: 'Gallop verse, bar 1, 4 bars' })).toHaveAttribute(
      'aria-selected',
      'true',
    );
  });

  it('drops a library groove on the Grooves lane at the bar under the pointer', async () => {
    const user = userEvent.setup();
    await renderApp();
    await user.click(screen.getByRole('tab', { name: 'Arranger' }));
    const lane = screen.getByRole('listbox', { name: 'Grooves' });
    document.elementFromPoint = vi.fn(() => lane);

    const row = screen.getByText('Gallop verse').closest('div');
    if (row === null) throw new Error('no row');
    fireEvent.pointerDown(row, { button: 0, clientX: 10, clientY: 10 });
    fireEvent.pointerMove(window, { clientX: 100, clientY: 200 });
    expect(useAppStore.getState().libraryDrag?.name).toBe('Gallop verse');
    fireEvent.pointerUp(window, { clientX: 125, clientY: 200 }); // bar 7 at 20px per bar

    await expect.poll(clips).toEqual([['Gallop verse', 6, 4]]);
    expect(useAppStore.getState().libraryDrag).toBeNull();
  });

  it('creates a new groove at the playhead and edits it in the editor', async () => {
    const user = userEvent.setup();
    await renderApp();
    await user.click(screen.getByRole('tab', { name: 'Arranger' }));

    await user.click(screen.getByRole('button', { name: '+ New groove' }));
    await user.selectOptions(
      within(screen.getByRole('group', { name: 'New groove' })).getByRole('combobox'),
      '2',
    );
    await user.click(screen.getByRole('button', { name: 'Create' }));

    await expect.poll(() => useAppStore.getState().workTab).toBe('editor');
    expect(screen.getByText('Clip at bar 1 · 2 bars · only this clip')).toBeInTheDocument();

    await user.click(screen.getByRole('button', { name: 'Back to arranger' }));
    await expect.poll(() => useAppStore.getState().workTab).toBe('arranger');
    expect(clips()).toEqual([['New groove', 0, 2]]);
  });

  it('renames a new groove in the editor header and in the inspector', async () => {
    const user = userEvent.setup();
    await renderApp();
    await user.click(screen.getByRole('tab', { name: 'Arranger' }));
    await user.click(screen.getByRole('button', { name: '+ New groove' }));
    await user.click(screen.getByRole('button', { name: 'Create' }));
    await expect.poll(() => useAppStore.getState().workTab).toBe('editor');

    const header = screen.getByRole('textbox', { name: 'Clip name' });
    expect(header).toHaveValue('New groove');
    await user.clear(header);
    await user.type(header, 'Intro groove{Enter}');
    expect(clips()).toEqual([['Intro groove', 0, 4]]);

    await user.click(screen.getByRole('button', { name: 'Back to arranger' }));
    const field = screen.getByRole('textbox', { name: 'Clip name' });
    expect(field).toHaveValue('Intro groove');
    await user.clear(field);
    await user.type(field, 'Big intro{Enter}');
    expect(clips()).toEqual([['Big intro', 0, 4]]);
    expect(screen.getByRole('option', { name: 'Big intro, bar 1, 4 bars' })).toBeInTheDocument();

    // Escape gives the old name back; Cmd/Ctrl+Z undoes the rename in the song.
    const renamed = screen.getByRole('textbox', { name: 'Clip name' });
    await user.clear(renamed);
    await user.type(renamed, 'Oops{Escape}');
    expect(renamed).toHaveValue('Big intro');
    expect(clips()).toEqual([['Big intro', 0, 4]]);
    screen.getByRole('listbox', { name: 'Grooves' }).focus();
    await user.keyboard('{Control>}z{/Control}');
    expect(clips()).toEqual([['Intro groove', 0, 4]]);
  });

  it('creates a clip with a double-click on a gap and opens a clip from the inspector', async () => {
    const user = userEvent.setup();
    await renderApp();
    await user.click(screen.getByRole('tab', { name: 'Arranger' }));

    fireEvent.doubleClick(screen.getByRole('listbox', { name: 'Grooves' }), { clientX: 45 });
    await expect.poll(clips).toEqual([['New groove', 2, 4]]);
    await expect.poll(() => useAppStore.getState().workTab).toBe('editor');

    await user.click(screen.getByRole('button', { name: 'Back to arranger' }));
    await user.click(screen.getByRole('button', { name: 'Open in editor' }));
    await expect.poll(() => useAppStore.getState().workTab).toBe('editor');
    expect(useAppStore.getState().openClipId).toBe(useAppStore.getState().song.clips[0]?.id);
  });

  it('picks a fill from the library in the inspector', async () => {
    const user = userEvent.setup();
    await renderApp();
    await user.click(screen.getByRole('tab', { name: 'Arranger' }));
    await user.click(screen.getByRole('button', { name: 'Add Gallop verse to the song' }));
    await expect.poll(clips).toHaveLength(1);

    await user.selectOptions(screen.getByRole('combobox', { name: 'Fill at the end' }), 'tom-run');
    await expect.poll(() => useAppStore.getState().song.clips[0]?.fill?.name).toBe('Tom run');
    expect(screen.getByRole('combobox', { name: 'Fill at the end' })).toHaveValue('tom-run');

    await user.selectOptions(screen.getByRole('combobox', { name: 'Fill at the end' }), '');
    expect(useAppStore.getState().song.clips[0]?.fill).toBeNull();
  });

  it('undoes in the history of the visible tab', async () => {
    const user = userEvent.setup();
    await renderApp();
    await user.click(screen.getByRole('tab', { name: 'Arranger' }));
    await user.click(screen.getByRole('button', { name: 'Add Gallop verse to the song' }));
    await expect.poll(clips).toHaveLength(1);

    screen.getByRole('listbox', { name: 'Grooves' }).focus();
    await user.keyboard('{Control>}z{/Control}');
    expect(clips()).toEqual([]);
    await user.keyboard('{Control>}{Shift>}z{/Shift}{/Control}');
    expect(clips()).toHaveLength(1);
  });
});
