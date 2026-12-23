import { describe, expect, it } from 'vitest';
import { laneAction } from './laneKeys';

const key = (name: string, modifiers: { altKey?: boolean; shiftKey?: boolean } = {}) => ({
  key: name,
  altKey: modifiers.altKey ?? false,
  shiftKey: modifiers.shiftKey ?? false,
});

describe('laneAction', () => {
  it('moves the selection between items and selects the first if none is', () => {
    expect(laneAction(key('ArrowRight'), 1, 3)).toEqual({ kind: 'select', index: 2 });
    expect(laneAction(key('ArrowRight'), 2, 3)).toEqual({ kind: 'select', index: 2 });
    expect(laneAction(key('ArrowLeft'), 0, 3)).toEqual({ kind: 'select', index: 0 });
    expect(laneAction(key('ArrowLeft'), -1, 3)).toEqual({ kind: 'select', index: 0 });
    expect(laneAction(key('ArrowLeft'), -1, 0)).toBeNull();
  });

  it('moves with Alt and resizes with Shift+Alt', () => {
    expect(laneAction(key('ArrowLeft', { altKey: true }), 1, 3)).toEqual({
      kind: 'move',
      delta: -1,
    });
    expect(laneAction(key('ArrowRight', { altKey: true, shiftKey: true }), 1, 3)).toEqual({
      kind: 'resize',
      delta: 1,
    });
    expect(laneAction(key('ArrowRight', { altKey: true }), -1, 3)).toBeNull();
  });

  it('opens with Enter and removes with Delete or Backspace', () => {
    expect(laneAction(key('Enter'), 0, 1)).toEqual({ kind: 'open' });
    expect(laneAction(key('Delete'), 0, 1)).toEqual({ kind: 'remove' });
    expect(laneAction(key('Backspace'), 0, 1)).toEqual({ kind: 'remove' });
    expect(laneAction(key('Enter'), -1, 1)).toBeNull();
    expect(laneAction(key('a'), 0, 1)).toBeNull();
  });
});
