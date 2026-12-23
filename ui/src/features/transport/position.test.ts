import { describe, expect, it } from 'vitest';
import { stoppedPlayhead } from '../../store/transportSlice';
import { positionDigits, positionText } from './position';

const playing = { playing: true, countingIn: false, bar: 1, beat: 2, tick: 0 };
const countingIn = { playing: true, countingIn: true, bar: 0, beat: 1, tick: 0 };

describe('position', () => {
  it('shows bar and beat as LED digits', () => {
    expect(positionDigits(playing)).toBe('002.3');
    expect(positionDigits({ ...playing, bar: 120 })).toBe('121.3');
  });

  it('shows the count-in and a stopped transport as LED digits', () => {
    expect(positionDigits(countingIn)).toBe('CNT.2');
    expect(positionDigits(stoppedPlayhead)).toBe('---.-');
  });

  it('says the position in words for screen readers', () => {
    expect(positionText(playing)).toBe('Bar 2 · Beat 3');
    expect(positionText(countingIn)).toBe('Count-in · Beat 2');
    expect(positionText(stoppedPlayhead)).toBe('Stopped');
  });
});
