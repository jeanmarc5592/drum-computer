import { act, render, screen } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, describe, expect, it } from 'vitest';
import {
  connectEngine,
  editPattern,
  flushPatternSync,
  openClipInEditor,
} from '../../bridge/engine';
import { songLimits, type GrooveState, type KitState } from '../../bridge/messages';
import { useAppStore } from '../../store/appStore';
import { FakeBridge } from '../../test/fakeBridge';
import { EditorHeader } from './EditorHeader';

const ready: GrooveState = {
  status: 'ready',
  name: 'Rock 1',
  bars: 2,
  notes: [36, 38, 42, 39],
  warnings: [],
  error: '',
  hits: [
    { tick: 0, note: 36, velocity: 100 },
    { tick: 0, note: 42, velocity: 100 },
    { tick: 960, note: 38, velocity: 100 },
    { tick: 960, note: 39, velocity: 100 },
  ],
  lengthInTicks: 7680,
  timeSignature: { numerator: 4, denominator: 4 },
  edited: false,
};

const kit: KitState = {
  status: 'ready',
  kitName: 'Rock Kit',
  progress: 1,
  availableNotes: [36, 38, 42],
  warnings: [],
  error: '',
  padSamples: [],
};

let disconnect: (() => void) | undefined;

afterEach(() => {
  disconnect?.();
  disconnect = undefined;
});

function renderConnected() {
  const bridge = new FakeBridge();
  disconnect = connectEngine(bridge);
  render(<EditorHeader />);
  return bridge;
}

function emit(bridge: FakeBridge, groove: GrooveState, kitState?: KitState) {
  act(() => {
    bridge.emitGrooveState(groove);
    if (kitState !== undefined) bridge.emitKitState(kitState);
  });
}

describe('EditorHeader', () => {
  it('says that no groove is loaded yet', () => {
    render(<EditorHeader />);
    expect(screen.getByText(/no groove loaded/i)).toBeInTheDocument();
  });

  it('opens the MIDI file dialog', async () => {
    const bridge = renderConnected();
    await userEvent.click(screen.getByRole('button', { name: /open midi/i }));
    expect(bridge.chooseGrooveCalls).toBe(1);
  });

  it('shows the name and length of the groove', () => {
    const bridge = renderConnected();
    emit(bridge, ready);
    expect(screen.getByText('Rock 1')).toBeInTheDocument();
    expect(screen.getByText('2 bars')).toBeInTheDocument();
  });

  it('shows a load error', () => {
    const bridge = renderConnected();
    emit(bridge, { ...ready, status: 'error', error: 'contains no notes' });
    expect(screen.getByRole('alert')).toHaveTextContent(
      /could not load rock 1: contains no notes/i,
    );
  });

  it('lists the warnings', async () => {
    const bridge = renderConnected();
    emit(bridge, { ...ready, warnings: ['tempo changes are ignored'] });
    await userEvent.click(screen.getByText('1 warning'));
    expect(screen.getByText('tempo changes are ignored')).toBeVisible();
  });

  it('lists the notes the kit has no sound for', () => {
    const bridge = renderConnected();
    emit(bridge, ready, kit);
    expect(screen.getByText(/no sound in rock kit for/i)).toHaveTextContent('39');
  });

  it('names notes the pads know', () => {
    const bridge = renderConnected();
    const ride = [
      { tick: 0, note: 36, velocity: 100 },
      { tick: 0, note: 51, velocity: 100 },
    ];
    emit(bridge, { ...ready, notes: [36, 51], hits: ride }, kit);
    expect(screen.getByText(/no sound in rock kit for/i)).toHaveTextContent('51 (Ride)');
  });

  it('does not list missing notes without a kit', () => {
    const bridge = renderConnected();
    emit(bridge, ready);
    expect(screen.queryByText(/no sound in/i)).not.toBeInTheDocument();
  });

  it('shows a failed dialog', async () => {
    const bridge = renderConnected();
    bridge.chooseGrooveResult = { ok: false, error: 'a file dialog is already open' };
    await userEvent.click(screen.getByRole('button', { name: /open midi/i }));
    expect(screen.getByRole('alert')).toHaveTextContent('a file dialog is already open');
  });

  it('lists missing notes from the edited pattern', () => {
    const bridge = renderConnected();
    emit(bridge, { ...ready, hits: [{ tick: 0, note: 36, velocity: 100 }] }, kit);
    expect(screen.queryByText(/no sound in/i)).not.toBeInTheDocument();

    act(() => {
      editPattern((pattern) => ({ ...pattern, hits: [{ tick: 0, note: 57, velocity: 100 }] }));
    });
    expect(screen.getByText(/no sound in rock kit for/i)).toHaveTextContent('57 (Crash 2)');
  });

  it('shows the length of the edited pattern and marks unsaved changes', () => {
    const bridge = renderConnected();
    emit(bridge, ready);
    expect(screen.queryByText(/unsaved changes/i)).not.toBeInTheDocument();

    act(() => {
      editPattern((pattern) => ({ ...pattern, lengthInTicks: 3 * 3840 }));
    });
    expect(screen.getByText('3 bars')).toBeInTheDocument();
    expect(screen.getByText(/unsaved changes/i)).toBeInTheDocument();
  });

  it('saves the pattern as a MIDI file', async () => {
    const bridge = renderConnected();
    expect(screen.getByRole('button', { name: /save as midi/i })).toBeDisabled();

    emit(bridge, ready);
    await userEvent.click(screen.getByRole('button', { name: /save as midi/i }));
    expect(bridge.saveGrooveCalls).toBe(1);
  });

  it('asks before another groove replaces unsaved changes', async () => {
    const bridge = renderConnected();
    emit(bridge, ready);
    act(() => {
      editPattern((pattern) => ({ ...pattern, hits: [] }));
    });
    await act(async () => {
      await flushPatternSync();
    });

    await userEvent.click(screen.getByRole('button', { name: /open midi/i }));
    expect(bridge.chooseGrooveCalls).toBe(0);
    expect(screen.getByText(/discard the unsaved changes/i)).toBeInTheDocument();

    await userEvent.click(screen.getByRole('button', { name: 'Cancel' }));
    expect(bridge.chooseGrooveCalls).toBe(0);

    await userEvent.click(screen.getByRole('button', { name: /open midi/i }));
    await userEvent.click(screen.getByRole('button', { name: /discard and open/i }));
    expect(bridge.chooseGrooveCalls).toBe(1);
    expect(useAppStore.getState().patternEdited).toBe(true); // until the new groove arrives
  });

  it('adds the pattern to the song and opens the arranger', async () => {
    const bridge = renderConnected();
    expect(screen.getByRole('button', { name: 'Add to song' })).toBeDisabled();

    emit(bridge, ready);
    await userEvent.click(screen.getByRole('button', { name: 'Add to song' }));

    const { song, workTab } = useAppStore.getState();
    expect(song.clips.map((clip) => [clip.groove.name, clip.startBar])).toEqual([['Rock 1', 0]]);
    expect(workTab).toBe('arranger');
  });

  it('says when the pattern does not fit into the song', async () => {
    const bridge = renderConnected();
    emit(bridge, ready);
    act(() => {
      useAppStore.getState().songStartBarChanged(songLimits.maxBars - 1);
    });
    await userEvent.click(screen.getByRole('button', { name: 'Add to song' }));
    expect(screen.getByRole('alert')).toHaveTextContent('The pattern does not fit into the song.');
  });

  it('does not offer "Add to song" for a clip of the song', async () => {
    const bridge = renderConnected();
    emit(bridge, ready);
    await userEvent.click(screen.getByRole('button', { name: 'Add to song' }));
    await act(async () => {
      await openClipInEditor(useAppStore.getState().song.clips[0]?.id ?? '');
    });
    expect(screen.getByRole('button', { name: 'Back to arranger' })).toBeInTheDocument();
    expect(screen.queryByRole('button', { name: 'Add to song' })).not.toBeInTheDocument();
  });
});
