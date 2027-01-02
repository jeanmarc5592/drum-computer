import { act, fireEvent, render, screen } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, describe, expect, it } from 'vitest';
import { connectEngine } from '../../bridge/engine';
import type { Playhead, TransportState } from '../../bridge/messages';
import { noGroove } from '../../store/grooveSlice';
import { noKit } from '../../store/kitSlice';
import { defaultTransport } from '../../store/transportSlice';
import { FakeBridge } from '../../test/fakeBridge';
import { useAppStore } from '../../store/appStore';
import { addSection, addTempoChange, newClip, placeClip } from '../arranger/songModel';
import { TopBar } from './TopBar';

let disconnect: (() => void) | undefined;

afterEach(() => {
  disconnect?.();
  disconnect = undefined;
});

function renderConnected(state: Partial<TransportState> = {}) {
  const bridge = new FakeBridge();
  disconnect = connectEngine(bridge);
  render(<TopBar />);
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

describe('TopBar', () => {
  it('starts and stops playback', async () => {
    const bridge = renderConnected();
    await userEvent.click(screen.getByRole('button', { name: 'Play' }));
    expect(bridge.transportUpdates).toEqual([{ playing: true }]);

    act(() => {
      bridge.emitTransportState({ ...defaultTransport, playing: true });
    });
    expect(screen.getByRole('button', { name: 'Play' })).toHaveAttribute('aria-pressed', 'true');
    await userEvent.click(screen.getByRole('button', { name: 'Stop' }));
    expect(bridge.transportUpdates).toEqual([{ playing: true }, { playing: false }]);
  });

  it('ignores Play while playing and Stop while stopped', async () => {
    const bridge = renderConnected();
    await userEvent.click(screen.getByRole('button', { name: 'Stop' }));
    act(() => {
      bridge.emitTransportState({ ...defaultTransport, playing: true });
    });
    await userEvent.click(screen.getByRole('button', { name: 'Play' }));
    expect(bridge.transportUpdates).toEqual([]);
  });

  it('toggles playback with Space', async () => {
    const bridge = renderConnected();
    await userEvent.keyboard(' ');
    expect(bridge.transportUpdates).toEqual([{ playing: true }]);
  });

  it('toggles playback with Space while a toggle button has the focus, without pressing it', async () => {
    const bridge = renderConnected();
    screen.getByRole('button', { name: 'Loop' }).focus();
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
    expect(tempo).toHaveDisplayValue('120.0');
  });

  it('shows the tempo from the engine', () => {
    renderConnected({ bpm: 97 });
    expect(screen.getByRole('spinbutton', { name: /tempo/i })).toHaveDisplayValue('97.0');
  });

  it('changes the time signature', async () => {
    const bridge = renderConnected();
    await userEvent.click(screen.getByRole('button', { name: /time signature/i }));
    await userEvent.selectOptions(screen.getByRole('combobox', { name: /beats per bar/i }), '7');
    await userEvent.selectOptions(screen.getByRole('combobox', { name: /beat unit/i }), '8');
    expect(bridge.transportUpdates).toEqual([
      { timeSignature: { numerator: 7, denominator: 4 } },
      { timeSignature: { numerator: 4, denominator: 8 } },
    ]);
  });

  it('switches loop, metronome and count-in', async () => {
    const bridge = renderConnected({ loop: true, metronome: true, countIn: false });
    expect(screen.getByRole('button', { name: 'Loop' })).toHaveAttribute('aria-pressed', 'true');
    expect(screen.getByRole('button', { name: 'Count-in' })).toHaveAttribute(
      'aria-pressed',
      'false',
    );
    await userEvent.click(screen.getByRole('button', { name: 'Loop' }));
    await userEvent.click(screen.getByRole('button', { name: 'Metronome' }));
    await userEvent.click(screen.getByRole('button', { name: 'Count-in' }));
    expect(bridge.transportUpdates).toEqual([
      { loop: false },
      { metronome: false },
      { countIn: true },
    ]);
  });

  it('sets the volumes', async () => {
    const bridge = renderConnected();
    screen.getByRole('slider', { name: /groove volume/i }).focus();
    await userEvent.keyboard('{Home}');
    screen.getByRole('slider', { name: /metronome volume/i }).focus();
    await userEvent.keyboard('{PageDown}');
    expect(bridge.transportUpdates).toEqual([{ grooveVolume: 0 }, { metronomeVolume: 0.9 }]);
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

  it('names the groove and the kit in the display', () => {
    const bridge = renderConnected();
    act(() => {
      bridge.emitGrooveState({ ...noGroove, status: 'ready', name: 'Gallop verse', bars: 1 });
      bridge.emitKitState({ ...noKit, status: 'ready', kitName: 'Muldjord kit' });
    });
    expect(screen.getByText('Gallop verse · Muldjord kit')).toBeInTheDocument();
  });

  it('names the groove being previewed in the display', () => {
    const bridge = renderConnected();
    act(() => {
      bridge.emitGrooveLibrary({
        grooves: [
          {
            id: 'blast',
            name: 'Blast beat',
            style: 'Metal',
            part: 'Chorus',
            bpm: 210,
            timeSignature: { numerator: 4, denominator: 4 },
            bars: 4,
            source: 'own',
          },
        ],
        problems: [],
      });
      bridge.emitLibraryPreview({ id: 'blast' });
    });
    expect(screen.getByText('Preview')).toBeInTheDocument();
    expect(screen.getByText('Blast beat')).toBeInTheDocument();
  });

  it('shows a failed transport action', async () => {
    const bridge = renderConnected();
    bridge.updateTransportResult = { ok: false, error: 'too many transport commands at once' };
    await userEvent.click(screen.getByRole('button', { name: 'Play' }));
    expect(screen.getByRole('alert')).toHaveTextContent('too many transport commands at once');
  });

  it('opens the audio settings', async () => {
    const bridge = renderConnected();
    await userEvent.click(screen.getByRole('button', { name: 'Audio settings' }));
    expect(bridge.openAudioSettingsCalls).toBe(1);
  });

  it('opens the audio settings with the keyboard and keeps playing', async () => {
    const bridge = renderConnected({ playing: true });
    screen.getByRole('slider', { name: /humanize velocity/i }).focus();
    await userEvent.tab();
    expect(screen.getByRole('button', { name: 'Audio settings' })).toHaveFocus();
    await userEvent.keyboard('{Enter}');
    expect(bridge.openAudioSettingsCalls).toBe(1);
    expect(bridge.transportUpdates).toEqual([]);
  });

  it('sets the humanize amounts', async () => {
    const bridge = renderConnected();
    screen.getByRole('slider', { name: /humanize timing/i }).focus();
    await userEvent.keyboard('{PageUp}{PageUp}{PageUp}');
    screen.getByRole('slider', { name: /humanize velocity/i }).focus();
    await userEvent.keyboard('{End}');
    expect(bridge.transportUpdates).toEqual([
      { humanizeTiming: 0.1 },
      { humanizeTiming: 0.2 },
      { humanizeTiming: 0.3 },
      { humanizeVelocity: 1 },
    ]);
  });

  it('shows the humanize amounts from the engine', () => {
    renderConnected({ humanizeTiming: 0.25, humanizeVelocity: 0.5 });
    const timing = screen.getByRole('slider', { name: /humanize timing/i });
    expect(timing).toHaveAttribute('aria-valuenow', '25');
    expect(timing).toHaveAttribute('aria-valuetext', '±5 ms');
    expect(screen.getByRole('slider', { name: /humanize velocity/i })).toHaveAttribute(
      'aria-valuetext',
      '±10 %',
    );
  });

  describe('in the Arranger tab', () => {
    function arrangeSong() {
      let song = useAppStore.getState().song;
      song = placeClip(
        song,
        newClip(
          {
            name: 'Intro beat',
            hits: [],
            lengthInTicks: 4 * 3840,
            timeSignature: { numerator: 4, denominator: 4 },
          },
          0,
        ),
      );
      song = placeClip(
        song,
        newClip(
          {
            name: 'Odd riff',
            hits: [],
            lengthInTicks: 2 * 3360,
            timeSignature: { numerator: 7, denominator: 8 },
          },
          4,
        ),
      );
      song = addSection(song, 'verse', 4, 2);
      song = addTempoChange(song, 4, 150);
      useAppStore.getState().songChanged(song);
      useAppStore.getState().workTabChanged('arranger');
    }

    it('shows the tempo, time signature, section and clip at the playhead', () => {
      arrangeSong();
      renderConnected({ bpm: 97 });
      expect(screen.getByRole('spinbutton', { name: /tempo/i })).toHaveDisplayValue('120.0');
      expect(screen.getByText('INTRO BEAT')).toBeInTheDocument();

      act(() => {
        useAppStore.getState().songStartBarChanged(5);
      });
      expect(screen.getByRole('spinbutton', { name: /tempo/i })).toHaveDisplayValue('150.0');
      expect(screen.getByText('VERSE 1 · ODD RIFF')).toBeInTheDocument();
      expect(screen.getByRole('button', { name: /time signature/i })).toHaveTextContent('7/8');
      expect(screen.getByText('Song')).toBeInTheDocument();
    });

    it('follows the playhead while the song plays', () => {
      arrangeSong();
      const bridge = renderConnected();
      emitPlayhead(bridge, {
        playing: true,
        countingIn: false,
        bar: 4,
        beat: 0,
        tick: 4 * 3840 + 100,
      });
      expect(screen.getByText('VERSE 1 · ODD RIFF')).toBeInTheDocument();
    });

    it('changes the tempo change in force at the playhead instead of the transport tempo', async () => {
      arrangeSong();
      useAppStore.getState().songStartBarChanged(5);
      const bridge = renderConnected();
      const field = screen.getByRole('spinbutton', { name: /tempo/i });
      await userEvent.clear(field);
      await userEvent.type(field, '160{Enter}');
      expect(useAppStore.getState().song.tempoChanges).toEqual([
        { bar: 0, bpm: 120 },
        { bar: 4, bpm: 160 },
      ]);
      expect(bridge.transportUpdates).toEqual([]);
    });

    it('locks the time signature, which comes from the clips', () => {
      arrangeSong();
      renderConnected();
      expect(screen.getByRole('button', { name: /time signature/i })).toBeDisabled();
    });

    it('names the song when nothing is at the playhead', () => {
      useAppStore.getState().workTabChanged('arranger');
      renderConnected();
      expect(screen.getByText('UNTITLED SONG')).toBeInTheDocument();
    });
  });
});
