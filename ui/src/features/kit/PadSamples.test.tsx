import { act, render, screen, within } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, describe, expect, it } from 'vitest';
import { connectEngine } from '../../bridge/engine';
import type { KitState, PadSampleState } from '../../bridge/messages';
import { useAppStore } from '../../store/appStore';
import { noKit } from '../../store/kitSlice';
import { FakeBridge } from '../../test/fakeBridge';
import { PadGrid } from './PadGrid';
import { menuPosition } from '../../components/ui/menuPosition';

const kit: KitState = { ...noKit, status: 'ready', kitName: 'Rock Kit', availableNotes: [36, 38] };

const kickSample: PadSampleState = {
  note: 36,
  name: 'big kick',
  status: 'ready',
  path: '/samples/big kick.wav',
  error: '',
};

let disconnect: (() => void) | undefined;

afterEach(() => {
  useAppStore.getState().padNamesReplaced({});
  disconnect?.();
  disconnect = undefined;
});

function renderWith(state: KitState) {
  const bridge = new FakeBridge();
  disconnect = connectEngine(bridge);
  render(<PadGrid />);
  act(() => {
    bridge.emitKitState(state);
  });
  return bridge;
}

function padCell(name: string) {
  return screen.getByRole('group', { name });
}

describe('pad samples', () => {
  it('gives every pad a sound menu button, also pads without a sound', () => {
    renderWith(kit);
    expect(screen.getAllByRole('button', { name: 'Sound options' })).toHaveLength(12);
    expect(within(padCell('Ride')).getByRole('button', { name: 'Sound options' })).toBeEnabled();
  });

  it('loads a sample onto a pad from its menu', async () => {
    const bridge = renderWith(kit);
    await userEvent.click(within(padCell('Kick')).getByRole('button', { name: 'Sound options' }));
    expect(screen.getByRole('menu', { name: 'Kick sound' })).toBeInTheDocument();
    await userEvent.click(screen.getByRole('menuitem', { name: 'Load sample…' }));
    expect(bridge.choosePadSampleCalls).toEqual([36]);
    expect(screen.queryByRole('menu')).not.toBeInTheDocument();
  });

  it('loads a sample onto a pad the kit has no sound for', async () => {
    const bridge = renderWith(noKit);
    await userEvent.click(within(padCell('China')).getByRole('button', { name: 'Sound options' }));
    await userEvent.click(screen.getByRole('menuitem', { name: 'Load sample…' }));
    expect(bridge.choosePadSampleCalls).toEqual([52]);
  });

  it('offers the kit sound back only for a pad with a sample', async () => {
    const bridge = renderWith({ ...kit, padSamples: [kickSample] });
    await userEvent.click(within(padCell('Snare')).getByRole('button', { name: 'Sound options' }));
    expect(screen.queryByRole('menuitem', { name: 'Back to kit sound' })).not.toBeInTheDocument();
    await userEvent.keyboard('{Escape}');

    await userEvent.click(
      within(padCell('big kick')).getByRole('button', { name: 'Sound options' }),
    );
    expect(screen.getByRole('menuitem', { name: 'Replace sample…' })).toBeInTheDocument();
    await userEvent.click(screen.getByRole('menuitem', { name: 'Back to kit sound' }));
    expect(bridge.clearPadSampleCalls).toEqual([36]);
  });

  it('names the pad after its sample and keeps the GM name next to the note', () => {
    renderWith({ ...kit, padSamples: [kickSample] });
    const pad = within(padCell('big kick')).getByRole('button', { name: /big kick/ });
    expect(pad).toHaveTextContent('Kick · 36');
    expect(within(pad).getByRole('img', { name: 'Own sample' })).toBeInTheDocument();
  });

  it('marks a missing or failed sample and says why', () => {
    renderWith({
      ...kit,
      padSamples: [
        { ...kickSample, status: 'missing' },
        {
          note: 38,
          name: 'snare',
          status: 'error',
          path: '/samples/snare.wav',
          error: 'snare.wav is longer than 30 seconds',
        },
      ],
    });
    expect(
      within(padCell('big kick')).getByRole('img', { name: 'Sample missing' }),
    ).toBeInTheDocument();
    expect(
      within(padCell('snare')).getByRole('img', { name: 'Sample failed' }),
    ).toBeInTheDocument();
    expect(screen.getByRole('alert')).toHaveTextContent('snare.wav is longer than 30 seconds');
  });

  it('marks a sample that is loading', () => {
    renderWith({ ...kit, padSamples: [{ ...kickSample, status: 'loading' }] });
    expect(
      within(padCell('big kick')).getByRole('img', { name: 'Sample loading' }),
    ).toBeInTheDocument();
  });

  it('opens the menu from the keyboard and closes it with Escape', async () => {
    renderWith(kit);
    const menuButton = within(padCell('Snare')).getByRole('button', { name: 'Sound options' });
    menuButton.focus();
    await userEvent.keyboard('{Enter}');
    expect(screen.getByRole('menuitem', { name: 'Load sample…' })).toHaveFocus();
    await userEvent.keyboard('{Escape}');
    expect(screen.queryByRole('menu')).not.toBeInTheDocument();
    expect(menuButton).toHaveFocus();
  });

  it('moves through the menu with the arrow keys', async () => {
    renderWith({ ...kit, padSamples: [kickSample] });
    await userEvent.click(
      within(padCell('big kick')).getByRole('button', { name: 'Sound options' }),
    );
    expect(screen.getByRole('menuitem', { name: 'Replace sample…' })).toHaveFocus();
    await userEvent.keyboard('{ArrowDown}');
    expect(screen.getByRole('menuitem', { name: 'Back to kit sound' })).toHaveFocus();
    await userEvent.keyboard('{ArrowDown}');
    expect(screen.getByRole('menuitem', { name: 'Rename…' })).toHaveFocus();
    await userEvent.keyboard('{ArrowDown}');
    expect(screen.getByRole('menuitem', { name: 'Replace sample…' })).toHaveFocus();
    await userEvent.keyboard('{ArrowUp}');
    expect(screen.getByRole('menuitem', { name: 'Rename…' })).toHaveFocus();
  });

  it('renames a pad from its menu and resets the name', async () => {
    renderWith(kit);
    await userEvent.click(within(padCell('Kick')).getByRole('button', { name: 'Sound options' }));
    await userEvent.click(screen.getByRole('menuitem', { name: 'Rename…' }));
    const field = within(screen.getByRole('dialog', { name: 'Rename Kick' })).getByRole('textbox', {
      name: 'Name',
    });
    expect(field).toHaveValue('Kick');
    expect(field).toHaveFocus();
    expect(screen.queryByRole('button', { name: 'Reset name' })).not.toBeInTheDocument();
    await userEvent.clear(field);
    await userEvent.type(field, '  Main kick {Enter}');
    expect(useAppStore.getState().padNames).toEqual({ 36: 'Main kick' });
    expect(
      within(padCell('Main kick')).getByRole('button', { name: /Main kick/ }),
    ).toHaveTextContent('Kick · 36');

    await userEvent.click(
      within(padCell('Main kick')).getByRole('button', { name: 'Sound options' }),
    );
    await userEvent.click(screen.getByRole('menuitem', { name: 'Rename…' }));
    await userEvent.click(screen.getByRole('button', { name: 'Reset name' }));
    expect(useAppStore.getState().padNames).toEqual({});
    expect(padCell('Kick')).toBeInTheDocument();
  });

  it('puts an own name above the sample name and leaves it on Escape', async () => {
    renderWith({ ...kit, padSamples: [kickSample] });
    act(() => {
      useAppStore.getState().padRenamed(36, 'Main kick');
    });
    expect(padCell('Main kick')).toBeInTheDocument();
    await userEvent.click(
      within(padCell('Main kick')).getByRole('button', { name: 'Sound options' }),
    );
    await userEvent.click(screen.getByRole('menuitem', { name: 'Rename…' }));
    await userEvent.type(screen.getByRole('textbox', { name: 'Name' }), ' 2{Escape}');
    expect(screen.queryByRole('dialog')).not.toBeInTheDocument();
    expect(useAppStore.getState().padNames).toEqual({ 36: 'Main kick' });
  });

  it('closes the menu on a click outside', async () => {
    renderWith(kit);
    await userEvent.click(within(padCell('Kick')).getByRole('button', { name: 'Sound options' }));
    await userEvent.click(screen.getByRole('heading', { name: 'Pads' }));
    expect(screen.queryByRole('menu')).not.toBeInTheDocument();
  });

  it('puts the menu above the page, outside the pad column', async () => {
    renderWith(kit);
    await userEvent.click(
      within(padCell('Crash 1')).getByRole('button', { name: 'Sound options' }),
    );
    const menu = screen.getByRole('menu', { name: 'Crash 1 sound' });
    expect(menu.parentElement).toBe(document.body);
    expect(menu).toHaveClass('fixed');
  });
});

describe('menuPosition', () => {
  const window = { width: 1280, height: 720 };
  const menu = { width: 160, height: 70 };

  it('puts the menu below its button with the right edges aligned', () => {
    const button = DOMRect.fromRect({ x: 1240, y: 260, width: 20, height: 20 });
    expect(menuPosition(button, menu, window)).toEqual({ left: 1100, top: 284 });
  });

  it('keeps the menu inside the window on the left and on the right', () => {
    const nearLeft = DOMRect.fromRect({ x: 20, y: 260, width: 20, height: 20 });
    const nearRight = DOMRect.fromRect({ x: 1275, y: 260, width: 20, height: 20 });
    expect(menuPosition(nearLeft, menu, window).left).toBe(8);
    expect(menuPosition(nearRight, menu, window).left).toBe(1280 - 160 - 8);
  });

  it('opens above its button when there is no room below', () => {
    const button = DOMRect.fromRect({ x: 1240, y: 680, width: 20, height: 20 });
    expect(menuPosition(button, menu, window).top).toBe(680 - 4 - 70);
  });
});
