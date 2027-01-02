import { act, fireEvent, render, screen, within } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { describe, expect, it, vi } from 'vitest';
import type { Pattern } from '../../bridge/messages';
import { useAppStore } from '../../store/appStore';
import { Arranger } from './Arranger';
import { newClip, placeClip } from './songModel';

function groove(name: string, bars = 4): Pattern {
  return {
    name,
    hits: [{ tick: 0, note: 36, velocity: 100 }],
    lengthInTicks: bars * 3840,
    timeSignature: { numerator: 4, denominator: 4 },
  };
}

/** A song with "Intro beat" at bars 1–4 and "Gallop verse" at bars 5–8. */
function setUpSong() {
  let song = useAppStore.getState().song;
  song = placeClip(song, newClip(groove('Intro beat'), 0));
  song = placeClip(song, newClip(groove('Gallop verse'), 4, { style: 'Metal', part: 'Verse' }));
  useAppStore.getState().songChanged(song);
  return song;
}

function clips() {
  return useAppStore
    .getState()
    .song.clips.map((clip) => [clip.groove.name, clip.startBar, clip.lengthBars]);
}

function renderArranger(onOpenClip = vi.fn()) {
  render(<Arranger onOpenClip={onOpenClip} />);
  return onOpenClip;
}

describe('Arranger', () => {
  it('shows the lanes, the song length and a hint while nothing is selected', () => {
    setUpSong();
    renderArranger();

    expect(screen.getByRole('listbox', { name: 'Sections' })).toBeInTheDocument();
    expect(screen.getByRole('listbox', { name: 'Grooves' })).toBeInTheDocument();
    expect(screen.getByRole('group', { name: 'Tempo' })).toBeInTheDocument();
    expect(screen.getByRole('group', { name: 'Time signature' })).toHaveTextContent('4/4');
    expect(screen.getByText('8 bars · 0:16')).toBeInTheDocument();
    expect(screen.getByRole('region', { name: 'Inspector' })).toHaveTextContent(/Select a clip/);
  });

  it('draws the bar lines in every lane, at the distance of the zoom', () => {
    setUpSong();
    renderArranger();
    const lanes = [
      screen.getByRole('listbox', { name: 'Sections' }),
      screen.getByRole('listbox', { name: 'Grooves' }),
      screen.getByRole('group', { name: 'Tempo' }),
      screen.getByRole('group', { name: 'Time signature' }),
    ];

    for (const lane of lanes) expect(lane.style.backgroundSize).toBe('80px 100%, 20px 100%');
    act(() => {
      useAppStore.getState().arrangerZoomChanged(8);
    });
    for (const lane of lanes) expect(lane.style.backgroundSize).toBe('32px 100%');
  });

  it('selects a clip on click and shows its settings', () => {
    setUpSong();
    renderArranger();

    const clip = screen.getByRole('option', { name: 'Gallop verse, bar 5, 4 bars' });
    fireEvent.pointerDown(clip, { button: 0, clientX: 90 });
    fireEvent.pointerUp(window, { clientX: 90 });

    expect(clip).toHaveAttribute('aria-selected', 'true');
    const inspector = screen.getByRole('region', { name: 'Inspector' });
    expect(within(inspector).getByRole('heading', { name: 'Gallop verse' })).toBeInTheDocument();
    expect(inspector).toHaveTextContent('Metal · Verse · 4-bar loop');
    expect(within(inspector).getByRole('spinbutton', { name: 'Length in bars' })).toHaveValue(4);
  });

  it('moves a clip by dragging, in one undo step', () => {
    setUpSong();
    renderArranger();

    const clip = screen.getByRole('option', { name: 'Intro beat, bar 1, 4 bars' });
    fireEvent.pointerDown(clip, { button: 0, clientX: 10 });
    fireEvent.pointerMove(window, { clientX: 30 });
    fireEvent.pointerMove(window, { clientX: 250 }); // 12 bars at 20px per bar
    fireEvent.pointerUp(window, { clientX: 250 });

    expect(clips()).toEqual([
      ['Gallop verse', 4, 4],
      ['Intro beat', 12, 4],
    ]);
    useAppStore.getState().songUndo();
    expect(clips()).toEqual([
      ['Intro beat', 0, 4],
      ['Gallop verse', 4, 4],
    ]);
  });

  it('changes the length with the right edge', () => {
    setUpSong();
    renderArranger();

    const clip = screen.getByRole('option', { name: 'Gallop verse, bar 5, 4 bars' });
    const edge = within(clip).getByTestId('clip-resize');
    fireEvent.pointerDown(edge, { button: 0, clientX: 160 });
    fireEvent.pointerMove(window, { clientX: 200 });
    fireEvent.pointerUp(window, { clientX: 200 });

    expect(clips()).toEqual([
      ['Intro beat', 0, 4],
      ['Gallop verse', 4, 6],
    ]);
  });

  it('duplicates and removes the selected clips', async () => {
    const user = userEvent.setup();
    setUpSong();
    renderArranger();

    const clip = screen.getByRole('option', { name: 'Intro beat, bar 1, 4 bars' });
    fireEvent.pointerDown(clip, { button: 0, clientX: 10 });
    fireEvent.pointerUp(window, { clientX: 10 });
    await user.click(screen.getByRole('button', { name: 'Duplicate' }));
    // The copy goes directly after the original and covers what is there.
    expect(clips()).toEqual([
      ['Intro beat', 0, 4],
      ['Intro beat', 4, 4],
    ]);

    await user.click(screen.getByRole('button', { name: 'Remove' }));
    expect(clips()).toEqual([['Intro beat', 0, 4]]);
  });

  it('adds a section over the selected clips and renames it', async () => {
    const user = userEvent.setup();
    setUpSong();
    renderArranger();

    const clip = screen.getByRole('option', { name: 'Gallop verse, bar 5, 4 bars' });
    fireEvent.pointerDown(clip, { button: 0, clientX: 90 });
    fireEvent.pointerUp(window, { clientX: 90 });
    await user.selectOptions(screen.getByRole('combobox', { name: 'Section type' }), 'chorus');
    await user.click(screen.getByRole('button', { name: 'Add section' }));

    expect(screen.getByRole('option', { name: 'Chorus 1, bars 5 to 8' })).toHaveAttribute(
      'aria-selected',
      'true',
    );
    const name = screen.getByRole('textbox', { name: 'Section name' });
    await user.clear(name);
    await user.type(name, 'Big chorus{Enter}');
    expect(useAppStore.getState().song.sections[0]?.name).toBe('Big chorus');
  });

  it('sets the playhead with a click on the ruler and the loop range with a drag', () => {
    setUpSong();
    renderArranger();
    const ruler = screen.getByRole('slider', { name: /Playhead bar/ });

    fireEvent.pointerDown(ruler, { button: 0, clientX: 65 });
    fireEvent.pointerUp(window, { clientX: 65 });
    expect(useAppStore.getState().songStartBar).toBe(3);
    expect(ruler).toHaveAttribute('aria-valuenow', '4');

    fireEvent.pointerDown(ruler, { button: 0, clientX: 25 });
    fireEvent.pointerMove(window, { clientX: 70 });
    fireEvent.pointerUp(window, { clientX: 70 });
    expect(useAppStore.getState().song.loopRange).toEqual({ startBar: 1, endBar: 4 });
    expect(screen.getByTestId('loop-range')).toBeInTheDocument();

    fireEvent.doubleClick(ruler);
    expect(useAppStore.getState().song.loopRange).toBeNull();
  });

  it('moves the playhead with the keyboard', async () => {
    const user = userEvent.setup();
    renderArranger();
    screen.getByRole('slider', { name: /Playhead bar/ }).focus();
    await user.keyboard('{ArrowRight}{ArrowRight}{PageDown}{ArrowLeft}');
    expect(useAppStore.getState().songStartBar).toBe(5);
    await user.keyboard('{Home}');
    expect(useAppStore.getState().songStartBar).toBe(0);
  });

  it('adds a tempo change with a click in the tempo lane and edits it', async () => {
    const user = userEvent.setup();
    setUpSong();
    renderArranger();

    fireEvent.pointerDown(screen.getByRole('group', { name: 'Tempo' }), { button: 0, clientX: 85 });
    expect(useAppStore.getState().song.tempoChanges).toEqual([
      { bar: 0, bpm: 120 },
      { bar: 4, bpm: 120 },
    ]);

    const field = screen.getByRole('spinbutton', { name: 'Tempo in BPM' });
    await user.clear(field);
    await user.type(field, '140{Enter}');
    expect(useAppStore.getState().song.tempoChanges[1]).toEqual({ bar: 4, bpm: 140 });
    expect(screen.getByRole('button', { name: 'Tempo 140 BPM at bar 5' })).toBeInTheDocument();
  });

  it('works the grooves lane with the keyboard', async () => {
    const user = userEvent.setup();
    const onOpenClip = renderArrangerWithSong();
    const lane = screen.getByRole('listbox', { name: 'Grooves' });
    lane.focus();

    await user.keyboard('{ArrowRight}');
    expect(screen.getByRole('option', { name: /Intro beat/ })).toHaveAttribute(
      'aria-selected',
      'true',
    );
    await user.keyboard('{ArrowRight}');
    expect(screen.getByRole('option', { name: /Gallop verse/ })).toHaveAttribute(
      'aria-selected',
      'true',
    );

    await user.keyboard('{Alt>}{ArrowRight}{/Alt}');
    expect(clips()).toEqual([
      ['Intro beat', 0, 4],
      ['Gallop verse', 5, 4],
    ]);
    await user.keyboard('{Shift>}{Alt>}{ArrowRight}{/Alt}{/Shift}');
    expect(clips()[1]).toEqual(['Gallop verse', 5, 5]);

    await user.keyboard('{Enter}');
    expect(onOpenClip).toHaveBeenCalledWith(useAppStore.getState().song.clips[1]?.id);

    await user.keyboard('{Delete}');
    expect(clips()).toEqual([['Intro beat', 0, 4]]);
  });

  it('opens a clip with a double-click', () => {
    const onOpenClip = renderArrangerWithSong();
    fireEvent.doubleClick(screen.getByRole('option', { name: /Gallop verse/ }));
    expect(onOpenClip).toHaveBeenCalledWith(useAppStore.getState().song.clips[1]?.id);
  });

  it('zooms between 8 and 64 pixels per bar and switches follow', async () => {
    const user = userEvent.setup();
    renderArranger();

    await user.click(screen.getByRole('button', { name: 'Zoom in' }));
    expect(useAppStore.getState().arrangerZoom).toBe(28);
    for (let step = 0; step < 8; step += 1) {
      const zoomOut = screen.getByRole('button', { name: 'Zoom out' });
      if (zoomOut.hasAttribute('disabled')) break;
      await user.click(zoomOut);
    }
    expect(useAppStore.getState().arrangerZoom).toBe(8);

    const follow = screen.getByRole('button', { name: 'Follow playhead' });
    expect(follow).toHaveAttribute('aria-pressed', 'true');
    await user.click(follow);
    expect(useAppStore.getState().followPlayhead).toBe(false);
  });

  it('draws the playhead at the start bar, and at the song position while playing', () => {
    setUpSong();
    useAppStore.getState().songStartBarChanged(2);
    renderArranger();
    const line = screen.getByTestId('song-playhead');
    expect(line).toHaveStyle({ left: `${String(112 + 2 * 20)}px` });

    act(() => {
      useAppStore
        .getState()
        .playheadReceived({ playing: true, countingIn: false, bar: 5, beat: 2, tick: 5.5 * 3840 });
    });
    expect(screen.getByTestId('song-playhead')).toHaveStyle({
      left: `${String(112 + 5.5 * 20)}px`,
    });
  });

  it('shows the error when the engine refuses the song', () => {
    useAppStore.getState().songSyncFailed('setSong: the song has more than 400000 hits');
    renderArranger();
    expect(screen.getByRole('alert')).toHaveTextContent('more than 400000 hits');
  });
});

function renderArrangerWithSong() {
  setUpSong();
  return renderArranger();
}
