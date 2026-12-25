import { act, render, screen } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, describe, expect, it } from 'vitest';
import { connectEngine } from '../../bridge/engine';
import { useAppStore } from '../../store/appStore';
import { FakeBridge } from '../../test/fakeBridge';
import { ExportDialog } from './ExportDialog';

let disconnect: (() => void) | undefined;

afterEach(() => {
  disconnect?.();
  disconnect = undefined;
});

function open(subject: 'song' | 'pattern') {
  const bridge = new FakeBridge();
  disconnect = connectEngine(bridge);
  render(<ExportDialog />);
  act(() => {
    useAppStore.getState().exportDialogOpened(subject);
  });
  return bridge;
}

describe('ExportDialog', () => {
  it('exports the pattern as WAV with the chosen repeats and format', async () => {
    const bridge = open('pattern');
    expect(screen.getByRole('dialog', { name: 'Export pattern' })).toBeInTheDocument();
    const repeats = screen.getByRole('spinbutton', { name: 'Repeats' });
    await userEvent.clear(repeats);
    await userEvent.type(repeats, '8');
    await userEvent.selectOptions(screen.getByRole('combobox', { name: 'Sample rate' }), '44100');
    await userEvent.selectOptions(screen.getByRole('combobox', { name: 'Bit depth' }), '16');
    await userEvent.click(screen.getByRole('button', { name: 'Export…' }));
    await expect
      .poll(() => bridge.audioExports)
      .toEqual([{ source: 'pattern', range: null, repeats: 8, sampleRate: 44100, bitDepth: 16 }]);
  });

  it('shows the progress, cancels and comes back to the form', async () => {
    const bridge = open('song');
    await userEvent.click(screen.getByRole('button', { name: 'Export…' }));
    await expect.poll(() => screen.queryByRole('progressbar')).toBeInTheDocument();
    act(() => {
      bridge.emitExportProgress({ fraction: 0.4 });
    });
    expect(screen.getByRole('progressbar', { name: 'Export progress' })).toHaveAttribute(
      'aria-valuenow',
      '40',
    );
    await userEvent.keyboard('{Escape}');
    expect(screen.getByRole('dialog')).toBeInTheDocument();
    await userEvent.click(screen.getByRole('button', { name: 'Cancel export' }));
    expect(bridge.cancelExportCalls).toBe(1);
    act(() => {
      bridge.emitExportDone({ ok: true, cancelled: true });
    });
    expect(screen.getByRole('button', { name: 'Export…' })).toBeInTheDocument();
  });

  it('names the written file and closes', async () => {
    const bridge = open('song');
    await userEvent.click(screen.getByRole('button', { name: 'Export…' }));
    await expect.poll(() => screen.queryByRole('progressbar')).toBeInTheDocument();
    act(() => {
      bridge.emitExportDone({ ok: true, cancelled: false, path: '/music/Song.wav' });
    });
    expect(screen.getByRole('status')).toHaveTextContent('Saved to /music/Song.wav');
    await userEvent.click(screen.getByRole('button', { name: 'Close' }));
    expect(screen.queryByRole('dialog')).not.toBeInTheDocument();
  });

  it('exports MIDI with humanize and the loop range, and shows errors', async () => {
    const bridge = open('song');
    act(() => {
      useAppStore.setState({
        song: { ...useAppStore.getState().song, loopRange: { startBar: 4, endBar: 12 } },
      });
    });
    await userEvent.click(screen.getByRole('radio', { name: 'MIDI' }));
    await userEvent.click(screen.getByRole('radio', { name: 'Loop: bars 5–12' }));
    await userEvent.click(screen.getByRole('checkbox', { name: 'Include humanize' }));
    bridge.exportMidiResult = { ok: false, error: 'could not write /music/Song.mid' };
    await userEvent.click(screen.getByRole('button', { name: 'Export…' }));
    await expect
      .poll(() => screen.queryByRole('alert'))
      .toHaveTextContent('could not write /music/Song.mid');
    expect(bridge.midiExports).toEqual([
      { source: 'song', range: { startBar: 4, endBar: 12 }, repeats: 4, humanize: true },
    ]);
  });

  it('closes with Escape or Cancel when nothing runs', async () => {
    open('pattern');
    await userEvent.keyboard('{Escape}');
    expect(screen.queryByRole('dialog')).not.toBeInTheDocument();
    act(() => {
      useAppStore.getState().exportDialogOpened('pattern');
    });
    await userEvent.click(screen.getByRole('button', { name: 'Cancel' }));
    expect(screen.queryByRole('dialog')).not.toBeInTheDocument();
  });
});
