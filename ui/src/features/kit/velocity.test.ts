import { describe, expect, it } from 'vitest';
import { velocityFromPosition } from './velocity';

const pad = { top: 100, height: 200 };

describe('velocityFromPosition', () => {
  it('is loudest at the top edge and softest at the bottom edge', () => {
    expect(velocityFromPosition(100, pad)).toBe(127);
    expect(velocityFromPosition(300, pad)).toBe(1);
  });

  it('scales linearly in between', () => {
    expect(velocityFromPosition(200, pad)).toBe(64);
    expect(velocityFromPosition(150, pad)).toBe(96);
  });

  it('clamps positions outside the pad', () => {
    expect(velocityFromPosition(50, pad)).toBe(127);
    expect(velocityFromPosition(400, pad)).toBe(1);
  });

  it('falls back to the keyboard velocity for a pad without height', () => {
    expect(velocityFromPosition(0, { top: 0, height: 0 })).toBe(100);
  });
});
