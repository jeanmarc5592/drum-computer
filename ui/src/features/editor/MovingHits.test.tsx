import { fireEvent, render, screen } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, describe, expect, it } from 'vitest';
import { connectEngine } from '../../bridge/engine';
import type { Pattern } from '../../bridge/messages';
import { useAppStore } from '../../store/appStore';
import { FakeBridge } from '../../test/fakeBridge';
import { PatternEditor } from './PatternEditor';

// Rows from the top: ... Hi-hat closed (5) ... Snare (10), Kick (11); cells are 24 × 28 px and
// the grid is 1/16 (240 ticks).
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

function renderEditor() {
  disconnect = connectEngine(new FakeBridge());
  useAppStore.getState().patternLoaded(oneBar, false);
  render(<PatternEditor />);
}

function hits() {
  return useAppStore.getState().pattern?.hits;
}

function cell(name: string) {
  return screen.getByRole('gridcell', { name });
}

function drag(
  from: Element,
  start: { x: number; y: number },
  end: { x: number; y: number },
  options: { altKey?: boolean } = {},
) {
  fireEvent.pointerDown(from, { button: 0, clientX: start.x, clientY: start.y });
  fireEvent.pointerMove(window, { clientX: end.x, clientY: end.y, ...options });
  fireEvent.pointerUp(window, { clientX: end.x, clientY: end.y });
}

describe('moving hits', () => {
  it('drags a hit by whole grid steps, in one undo step', () => {
    renderEditor();
    drag(cell('Kick, bar 1, step 1'), { x: 5, y: 320 }, { x: 53, y: 320 });

    expect(hits()).toEqual([
      { tick: 250, note: 38, velocity: 64 },
      { tick: 480, note: 36, velocity: 100 },
    ]);
    useAppStore.getState().undo();
    expect(hits()).toEqual(oneBar.hits);
  });

  it('keeps the offset from the grid, and moves by single ticks with Alt', () => {
    renderEditor();
    drag(cell('Snare, bar 1, step 2'), { x: 30, y: 290 }, { x: 54, y: 290 });
    expect(hits()?.[1]).toEqual({ tick: 490, note: 38, velocity: 64 });

    drag(cell('Snare, bar 1, step 3'), { x: 54, y: 290 }, { x: 84, y: 290 }, { altKey: true });
    expect(hits()?.[1]).toEqual({ tick: 790, note: 38, velocity: 64 });
  });

  it('moves a hit to another pad, replacing a hit there at the same tick', () => {
    renderEditor();
    drag(cell('Kick, bar 1, step 1'), { x: 5, y: 320 }, { x: 5, y: 292 });
    expect(hits()).toEqual([
      { tick: 0, note: 38, velocity: 100 },
      { tick: 250, note: 38, velocity: 64 },
    ]);
  });

  it('selects hits with a rectangle and moves them together', () => {
    renderEditor();
    fireEvent.pointerDown(cell('Hi-hat closed, bar 1, step 1'), {
      button: 0,
      clientX: 5,
      clientY: 150,
    });
    fireEvent.pointerMove(window, { clientX: 40, clientY: 330 });
    expect(screen.getByTestId('selection-rectangle')).toBeInTheDocument();
    fireEvent.pointerUp(window, { clientX: 40, clientY: 330 });

    expect(screen.queryByTestId('selection-rectangle')).not.toBeInTheDocument();
    expect(useAppStore.getState().hitSelection).toEqual(['0:36', '250:38']);
    expect(hits()).toEqual(oneBar.hits); // no hit added

    drag(cell('Kick, bar 1, step 1'), { x: 5, y: 320 }, { x: 77, y: 320 });
    expect(hits()).toEqual([
      { tick: 720, note: 36, velocity: 100 },
      { tick: 970, note: 38, velocity: 64 },
    ]);
  });

  it('ends the rectangle in the cell under the pointer, up to its last pixel', () => {
    renderEditor();
    // Cells are 24px wide and start after 1px for the first bar line: step 2 ends at 49px.
    const selectTo = (clientX: number) => {
      fireEvent.pointerDown(cell('Hi-hat closed, bar 1, step 1'), {
        button: 0,
        clientX: 5,
        clientY: 150,
      });
      fireEvent.pointerMove(window, { clientX, clientY: 330 });
      const width = screen.getByTestId('selection-rectangle').getAttribute('width');
      fireEvent.pointerUp(window, { clientX, clientY: 330 });
      return Number(width) / 24;
    };

    expect(selectTo(48.5)).toBe(2);
    expect(selectTo(49.5)).toBe(3);
  });

  it('adds hits to the selection and takes them out with Shift-click', () => {
    renderEditor();
    fireEvent.pointerDown(cell('Kick, bar 1, step 1'), { button: 0, shiftKey: true });
    fireEvent.pointerDown(cell('Snare, bar 1, step 2'), { button: 0, shiftKey: true });
    expect(useAppStore.getState().hitSelection).toEqual(['0:36', '250:38']);
    fireEvent.pointerDown(cell('Kick, bar 1, step 1'), { button: 0, shiftKey: true });
    expect(useAppStore.getState().hitSelection).toEqual(['250:38']);
    expect(hits()).toEqual(oneBar.hits);
  });

  it('still adds and removes hits with a click', async () => {
    renderEditor();
    await userEvent.click(cell('Kick, bar 1, step 1'));
    expect(hits()).toEqual([{ tick: 250, note: 38, velocity: 64 }]);
    await userEvent.click(cell('Kick, bar 1, step 3'));
    expect(hits()).toContainEqual({ tick: 480, note: 36, velocity: 100 });
  });

  it('selects all, moves, removes and clears with the keyboard', async () => {
    const user = userEvent.setup();
    renderEditor();
    screen.getByRole('grid').focus();

    await user.keyboard('{Control>}a{/Control}');
    expect(useAppStore.getState().hitSelection).toHaveLength(2);
    await user.keyboard('{Control>}{ArrowRight}{/Control}');
    expect(hits()).toEqual([
      { tick: 240, note: 36, velocity: 100 },
      { tick: 490, note: 38, velocity: 64 },
    ]);
    await user.keyboard('{Escape}');
    expect(useAppStore.getState().hitSelection).toEqual([]);

    await user.keyboard('{Control>}a{/Control}{Delete}');
    expect(hits()).toEqual([]);
  });

  it('moves the hits in the cursor cell with Cmd/Ctrl+arrows when nothing is selected', async () => {
    const user = userEvent.setup();
    renderEditor();
    await user.click(cell('Snare, bar 1, step 1')); // adds a snare at tick 0, cursor there
    await user.keyboard('{Control>}{ArrowDown}{/Control}');
    expect(hits()).toEqual([
      { tick: 0, note: 36, velocity: 100 },
      { tick: 250, note: 38, velocity: 64 },
    ]);
  });

  it('extends a rectangular selection with Shift+arrows', async () => {
    const user = userEvent.setup();
    renderEditor();
    screen.getByRole('grid').focus();
    // The cursor starts at the top left; go to the snare row.
    await user.keyboard('{ArrowDown>10/}');
    await user.keyboard('{Shift>}{ArrowRight}{ArrowDown}{/Shift}');
    expect(useAppStore.getState().hitSelection).toEqual(['0:36', '250:38']);
  });
});
