import { act, fireEvent, render, screen, within } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, describe, expect, it } from 'vitest';
import { connectEngine, flushPatternSync } from '../../bridge/engine';
import type { Pattern } from '../../bridge/messages';
import { useAppStore } from '../../store/appStore';
import { noKit } from '../../store/kitSlice';
import { defaultTransport } from '../../store/transportSlice';
import { FakeBridge } from '../../test/fakeBridge';
import { PatternEditor } from './PatternEditor';

const oneBar: Pattern = {
  name: 'Test',
  hits: [
    { tick: 0, note: 36, velocity: 100 },
    { tick: 250, note: 38, velocity: 64 }, // off the 1/16 grid
  ],
  lengthInTicks: 3840,
  timeSignature: { numerator: 4, denominator: 4 },
};

let disconnect: (() => void) | undefined;

afterEach(() => {
  disconnect?.();
  disconnect = undefined;
});

function renderEditor(pattern: Pattern | null = oneBar) {
  const bridge = new FakeBridge();
  disconnect = connectEngine(bridge);
  if (pattern !== null) useAppStore.getState().patternLoaded(pattern, false);
  render(<PatternEditor />);
  return bridge;
}

async function lastSent(bridge: FakeBridge) {
  await act(async () => {
    await flushPatternSync();
  });
  return bridge.patterns.at(-1);
}

describe('PatternEditor', () => {
  it('invites to load or create a pattern when there is none', () => {
    renderEditor(null);
    expect(screen.getByText(/load a groove or start a new pattern/i)).toBeInTheDocument();
  });

  it('shows filled cells, including off-grid hits', () => {
    renderEditor();
    expect(screen.getByRole('gridcell', { name: 'Kick, bar 1, step 1' })).toHaveAttribute(
      'aria-selected',
      'true',
    );
    expect(screen.getByRole('gridcell', { name: 'Snare, bar 1, step 2' })).toHaveAttribute(
      'aria-selected',
      'true',
    );
    expect(screen.getByRole('gridcell', { name: 'Snare, bar 1, step 1' })).toHaveAttribute(
      'aria-selected',
      'false',
    );
  });

  it('adds a hit by clicking an empty cell', async () => {
    const bridge = renderEditor();
    await userEvent.click(screen.getByRole('gridcell', { name: 'Hi-hat closed, bar 1, step 3' }));
    expect((await lastSent(bridge))?.hits).toContainEqual({ tick: 480, note: 42, velocity: 100 });
    expect(useAppStore.getState().patternEdited).toBe(true);
  });

  it('removes hits by clicking a filled cell', async () => {
    const bridge = renderEditor();
    await userEvent.click(screen.getByRole('gridcell', { name: 'Snare, bar 1, step 2' }));
    expect((await lastSent(bridge))?.hits).toEqual([{ tick: 0, note: 36, velocity: 100 }]);
  });

  it('follows the grid resolution', async () => {
    const bridge = renderEditor();
    await userEvent.selectOptions(screen.getByRole('combobox', { name: 'Grid' }), '1/8 triplets');
    await userEvent.click(screen.getByRole('gridcell', { name: 'Ride, bar 1, step 2' }));
    expect((await lastSent(bridge))?.hits).toContainEqual({ tick: 320, note: 51, velocity: 100 });
  });

  it('edits with the keyboard', async () => {
    const bridge = renderEditor();
    screen.getByRole('grid').focus();

    // The cursor starts on the top row; go down to the kick (last row) and one step right.
    for (let i = 0; i < 11; i += 1) await userEvent.keyboard('{ArrowDown}');
    await userEvent.keyboard('{ArrowRight}{Enter}');
    expect((await lastSent(bridge))?.hits).toContainEqual({ tick: 240, note: 36, velocity: 100 });

    await userEvent.keyboard('{Alt>}{ArrowDown}{/Alt}');
    expect((await lastSent(bridge))?.hits).toContainEqual({ tick: 240, note: 36, velocity: 90 });
  });

  it('shows and edits the velocities of the selected row', async () => {
    const bridge = renderEditor();
    await userEvent.click(screen.getByRole('gridcell', { name: 'Kick, bar 1, step 1' })); // removes it
    await userEvent.click(screen.getByRole('gridcell', { name: 'Kick, bar 1, step 1' })); // adds it back

    const slider = screen.getByRole('slider', { name: 'Kick velocity, bar 1, step 1' });
    expect(slider).toHaveAttribute('aria-valuenow', '100');

    slider.focus();
    await userEvent.keyboard('{Shift>}{ArrowUp}{/Shift}{ArrowUp}');
    expect((await lastSent(bridge))?.hits[0]?.velocity).toBe(111);
  });

  it('sets a velocity by dragging in the lane', async () => {
    const bridge = renderEditor();
    await userEvent.click(screen.getByRole('gridcell', { name: 'Snare, bar 1, step 3' }));
    const lane = screen.getByRole('group', { name: 'Velocity of Snare' });
    lane.getBoundingClientRect = () => ({ top: 100, height: 72 }) as DOMRect;
    const slider = screen.getByRole('slider', { name: 'Snare velocity, bar 1, step 2' });
    slider.setPointerCapture = () => undefined;
    slider.hasPointerCapture = () => true;

    fireEvent.pointerDown(slider, { pointerId: 1, clientY: 136 }); // halfway up
    expect((await lastSent(bridge))?.hits.find((hit) => hit.tick === 250)?.velocity).toBe(64);
    fireEvent.pointerMove(slider, { pointerId: 1, clientY: 100 }); // the top
    expect((await lastSent(bridge))?.hits.find((hit) => hit.tick === 250)?.velocity).toBe(127);
  });

  it('continues the bar and beat lines of the grid in the velocity lane', () => {
    renderEditor({
      ...oneBar,
      lengthInTicks: 2880,
      timeSignature: { numerator: 6, denominator: 8 },
    });
    const linesIn = (element: HTMLElement) => ({
      bars: within(element)
        .getAllByTestId('bar-line')
        .map((line) => line.getAttribute('x1')),
      beats: within(element)
        .getAllByTestId('beat-line')
        .map((line) => line.getAttribute('x1')),
    });

    // 12 steps of 24px after 1px for the first line; the second beat starts at the fourth eighth.
    // Beat lines are 1px wide and start at their tick, so they are drawn around its first half pixel.
    const expected = { bars: ['1', '289'], beats: ['145.5'] };
    expect(linesIn(screen.getByRole('grid'))).toEqual(expected);
    expect(linesIn(screen.getByRole('group', { name: 'Velocity of China' }))).toEqual(expected);
  });

  it('changes the length and undoes it', async () => {
    const bridge = renderEditor();
    await userEvent.selectOptions(screen.getByRole('combobox', { name: 'Length' }), '4 bars');
    expect((await lastSent(bridge))?.lengthInTicks).toBe(4 * 3840);

    await userEvent.click(screen.getByRole('button', { name: 'Undo' }));
    expect((await lastSent(bridge))?.lengthInTicks).toBe(3840);

    await userEvent.click(screen.getByRole('button', { name: 'Redo' }));
    expect((await lastSent(bridge))?.lengthInTicks).toBe(4 * 3840);
  });

  it('undoes with Cmd+Z and redoes with Shift+Cmd+Z', async () => {
    const bridge = renderEditor();
    await userEvent.click(screen.getByRole('gridcell', { name: 'Snare, bar 1, step 2' }));
    await userEvent.keyboard('{Meta>}z{/Meta}');
    expect((await lastSent(bridge))?.hits).toHaveLength(2);
    await userEvent.keyboard('{Meta>}{Shift>}z{/Shift}{/Meta}');
    expect((await lastSent(bridge))?.hits).toHaveLength(1);
  });

  it('creates a new pattern in the current time signature', async () => {
    const bridge = renderEditor(null);
    act(() => {
      bridge.emitTransportState({
        ...defaultTransport,
        timeSignature: { numerator: 6, denominator: 8 },
      });
    });
    await userEvent.click(screen.getByRole('button', { name: 'New pattern…' }));
    await userEvent.selectOptions(screen.getByRole('combobox', { name: 'Bars' }), '4');
    await userEvent.click(screen.getByRole('button', { name: 'Create' }));

    expect(await lastSent(bridge)).toEqual({
      name: 'Untitled',
      hits: [],
      lengthInTicks: 4 * 2880,
      timeSignature: { numerator: 6, denominator: 8 },
    });
  });

  it('warns before a new pattern replaces unsaved changes', async () => {
    renderEditor();
    await userEvent.click(screen.getByRole('gridcell', { name: 'Snare, bar 1, step 2' }));
    await userEvent.click(screen.getByRole('button', { name: 'New pattern…' }));

    expect(
      within(screen.getByRole('group', { name: 'New pattern' })).getByText(/unsaved changes/i),
    ).toBeInTheDocument();
    await userEvent.click(screen.getByRole('button', { name: 'Cancel' }));
    expect(useAppStore.getState().pattern?.name).toBe('Test');
  });

  it('dims rows the kit has no sound for', () => {
    const bridge = renderEditor();
    act(() => {
      bridge.emitKitState({
        status: 'ready',
        kitName: 'Kit',
        progress: 1,
        availableNotes: [36, 38],
        warnings: [],
        error: '',
        padSamples: [],
      });
    });
    expect(screen.getByRole('row', { name: 'Ride' })).toHaveAttribute('opacity', '0.45');
    expect(screen.getByRole('row', { name: 'Kick' })).toHaveAttribute('opacity', '1');
  });

  it('names the rows after the pads, with their own name or their sample', () => {
    const bridge = renderEditor();
    act(() => {
      bridge.emitKitState({
        ...noKit,
        padSamples: [
          { note: 36, name: 'big kick', status: 'ready', path: '/s/big kick.wav', error: '' },
        ],
      });
      useAppStore.getState().padRenamed(51, 'Sabian ride');
    });
    expect(screen.getByRole('row', { name: 'big kick' })).toBeInTheDocument();
    expect(screen.getByRole('row', { name: 'Sabian ride' })).toBeInTheDocument();
    expect(
      screen.getByRole('gridcell', { name: 'Sabian ride, bar 1, step 1' }),
    ).toBeInTheDocument();
    expect(screen.getByRole('row', { name: 'Snare' })).toBeInTheDocument();
    act(() => {
      useAppStore.getState().padNamesReplaced({});
    });
  });

  it('shows a failed pattern update', async () => {
    const bridge = renderEditor();
    bridge.setPatternResult = { ok: false, error: 'setPattern: too many hits' };
    await userEvent.click(screen.getByRole('gridcell', { name: 'Ride, bar 1, step 1' }));
    await lastSent(bridge);
    expect(screen.getByRole('alert')).toHaveTextContent('setPattern: too many hits');
  });

  it('undoes a whole velocity drag in one step', async () => {
    renderEditor();
    await userEvent.click(screen.getByRole('gridcell', { name: 'Snare, bar 1, step 3' }));
    const lane = screen.getByRole('group', { name: 'Velocity of Snare' });
    lane.getBoundingClientRect = () => ({ top: 100, height: 72 }) as DOMRect;
    const slider = screen.getByRole('slider', { name: 'Snare velocity, bar 1, step 2' });
    slider.setPointerCapture = () => undefined;
    slider.hasPointerCapture = () => true;
    const undoSteps = useAppStore.getState().undoStack.length;

    fireEvent.pointerDown(slider, { pointerId: 1, clientY: 136 });
    fireEvent.pointerMove(slider, { pointerId: 1, clientY: 120 });
    fireEvent.pointerMove(slider, { pointerId: 1, clientY: 100 });

    expect(useAppStore.getState().undoStack).toHaveLength(undoSteps + 1);
    await userEvent.click(screen.getByRole('button', { name: 'Undo' }));
    expect(useAppStore.getState().pattern?.hits.find((hit) => hit.tick === 250)?.velocity).toBe(64);
  });

  it('hides the playhead while a library groove is previewed', () => {
    const bridge = renderEditor();
    const playheadLine = () => document.querySelector('line.stroke-ink.stroke-2');

    act(() => {
      bridge.emitPlayhead({ playing: true, countingIn: false, bar: 0, beat: 1, tick: 960 });
    });
    expect(playheadLine()).not.toBeNull();

    act(() => {
      bridge.emitLibraryPreview({ id: 'blast' });
    });
    expect(playheadLine()).toBeNull();
  });
});
