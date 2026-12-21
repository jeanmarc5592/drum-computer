import { act, fireEvent, render, screen } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, describe, expect, it } from 'vitest';
import { connectEngine } from '../../bridge/engine';
import type { Playhead, TransportState } from '../../bridge/messages';
import { defaultTransport } from '../../store/transportSlice';
import { FakeBridge } from '../../test/fakeBridge';
import { TransportBar } from './TransportBar';

let disconnect: (() => void) | undefined;

afterEach(() => {
  disconnect?.();
  disconnect = undefined;
});

function renderConnected(state: Partial<TransportState> = {}) {
  const bridge = new FakeBridge();
  disconnect = connectEngine(bridge);
  render(<TransportBar />);
  act(() => {
    bridge.emitTransportState({ ...defaultTransport, ...state });
  });
  return bridge;
}

function emitPlayhead(bridge: FakeBridge, playhead: Playhead) {
  act(() => {
    bridge.emitPlayhead(playhead);
  });
}

describe('TransportBar', () => {
  it('starts and stops playback', async () => {
    const bridge = renderConnected();
    await userEvent.click(screen.getByRole('button', { name: 'Play' }));
    expect(bridge.transportUpdates).toEqual([{ playing: true }]);

    act(() => {
      bridge.emitTransportState({ ...defaultTransport, playing: true });
    });
    await userEvent.click(screen.getByRole('button', { name: 'Stop' }));
    expect(bridge.transportUpdates).toEqual([{ playing: true }, { playing: false }]);
  });

  it('toggles playback with Space', async () => {
    const bridge = renderConnected();
    await userEvent.keyboard(' ');
    expect(bridge.transportUpdates).toEqual([{ playing: true }]);
  });

  it('toggles playback with Space while a checkbox has the focus, without ticking it', async () => {
    const bridge = renderConnected();
    screen.getByRole('checkbox', { name: 'Loop' }).focus();
    await userEvent.keyboard(' ');
    expect(bridge.transportUpdates).toEqual([{ playing: true }]);
  });

  it('ignores Space while typing in the tempo field', async () => {
    const bridge = renderConnected();
    await userEvent.click(screen.getByRole('spinbutton', { name: /tempo/i }));
    await userEvent.keyboard(' ');
    expect(bridge.transportUpdates).toEqual([]);
  });

  it('ignores a held Space', () => {
    const bridge = renderConnected();
    fireEvent.keyDown(window, { key: ' ', code: 'Space', repeat: true });
    expect(bridge.transportUpdates).toEqual([]);
  });

  it('sends a new tempo when the field is confirmed', async () => {
    const bridge = renderConnected();
    const tempo = screen.getByRole('spinbutton', { name: /tempo/i });
    await userEvent.clear(tempo);
    await userEvent.type(tempo, '142.5{Enter}');
    expect(bridge.transportUpdates).toEqual([{ bpm: 142.5 }]);
  });

  it('rejects a tempo out of range and shows the engine value again', async () => {
    const bridge = renderConnected({ bpm: 120 });
    const tempo = screen.getByRole('spinbutton', { name: /tempo/i });
    await userEvent.clear(tempo);
    await userEvent.type(tempo, '400');
    await userEvent.tab();
    expect(bridge.transportUpdates).toEqual([]);
    expect(screen.getByRole('alert')).toHaveTextContent(/20.*300/);
    expect(tempo).toHaveValue(120);
  });

  it('shows the tempo from the engine', () => {
    renderConnected({ bpm: 97 });
    expect(screen.getByRole('spinbutton', { name: /tempo/i })).toHaveValue(97);
  });

  it('changes the time signature', async () => {
    const bridge = renderConnected();
    await userEvent.selectOptions(screen.getByRole('combobox', { name: /beats per bar/i }), '7');
    await userEvent.selectOptions(screen.getByRole('combobox', { name: /beat unit/i }), '8');
    expect(bridge.transportUpdates).toEqual([
      { timeSignature: { numerator: 7, denominator: 4 } },
      { timeSignature: { numerator: 4, denominator: 8 } },
    ]);
  });

  it('switches loop, metronome and count-in', async () => {
    const bridge = renderConnected({ loop: true, metronome: true, countIn: false });
    await userEvent.click(screen.getByRole('checkbox', { name: 'Loop' }));
    await userEvent.click(screen.getByRole('checkbox', { name: 'Metronome' }));
    await userEvent.click(screen.getByRole('checkbox', { name: 'Count-in' }));
    expect(bridge.transportUpdates).toEqual([
      { loop: false },
      { metronome: false },
      { countIn: true },
    ]);
  });

  it('sets the volumes', () => {
    const bridge = renderConnected();
    fireEvent.change(screen.getByRole('slider', { name: /groove volume/i }), {
      target: { value: '40' },
    });
    fireEvent.change(screen.getByRole('slider', { name: /metronome volume/i }), {
      target: { value: '75' },
    });
    expect(bridge.transportUpdates).toEqual([{ grooveVolume: 0.4 }, { metronomeVolume: 0.75 }]);
  });

  it('shows the position while playing', () => {
    const bridge = renderConnected({ playing: true });
    emitPlayhead(bridge, { playing: true, countingIn: false, bar: 1, beat: 2, tick: 0 });
    expect(screen.getByRole('status')).toHaveTextContent('Bar 2 · Beat 3');
  });

  it('shows the count-in', () => {
    const bridge = renderConnected({ playing: true, countingIn: true });
    emitPlayhead(bridge, { playing: true, countingIn: true, bar: 0, beat: 1, tick: 0 });
    expect(screen.getByRole('status')).toHaveTextContent('Count-in · Beat 2');
  });

  it('shows that playback is stopped', () => {
    renderConnected();
    expect(screen.getByRole('status')).toHaveTextContent('Stopped');
  });

  it('shows a failed transport action', async () => {
    const bridge = renderConnected();
    bridge.updateTransportResult = { ok: false, error: 'too many transport commands at once' };
    await userEvent.click(screen.getByRole('button', { name: 'Play' }));
    expect(screen.getByRole('alert')).toHaveTextContent('too many transport commands at once');
  });

  it('sets the humanize amounts', () => {
    const bridge = renderConnected();
    fireEvent.change(screen.getByRole('slider', { name: /humanize timing/i }), {
      target: { value: '30' },
    });
    fireEvent.change(screen.getByRole('slider', { name: /humanize velocity/i }), {
      target: { value: '100' },
    });
    expect(bridge.transportUpdates).toEqual([{ humanizeTiming: 0.3 }, { humanizeVelocity: 1 }]);
  });

  it('shows the humanize amounts from the engine', () => {
    renderConnected({ humanizeTiming: 0.25 });
    expect(screen.getByRole('slider', { name: /humanize timing/i })).toHaveValue('25');
  });
});
