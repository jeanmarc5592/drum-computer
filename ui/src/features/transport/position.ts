import type { Playhead } from '../../bridge/messages';

/** The position as a screen reader should hear it. */
export function positionText(playhead: Playhead): string {
  if (!playhead.playing) return 'Stopped';
  const beat = `Beat ${String(playhead.beat + 1)}`;
  return playhead.countingIn ? `Count-in · ${beat}` : `Bar ${String(playhead.bar + 1)} · ${beat}`;
}

/** The position as the LED digits show it: bar.beat, such as 002.3. */
export function positionDigits(playhead: Playhead): string {
  if (!playhead.playing) return '---.-';
  const beat = String(playhead.beat + 1);
  if (playhead.countingIn) return `CNT.${beat}`;
  return `${String(playhead.bar + 1).padStart(3, '0')}.${beat}`;
}
