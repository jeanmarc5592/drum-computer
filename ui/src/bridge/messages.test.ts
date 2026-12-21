import { describe, expect, it } from 'vitest';
import {
  isChooseKitResult,
  isEngineInfo,
  isKitState,
  isPingResult,
  isTriggerPadResult,
} from './messages';

describe('isPingResult', () => {
  it('accepts a successful reply', () => {
    expect(isPingResult({ ok: true, reply: 'pong', echo: 'hi' })).toBe(true);
  });

  it('accepts an error reply', () => {
    expect(isPingResult({ ok: false, error: 'bad input' })).toBe(true);
  });

  it.each([null, undefined, 'pong', 42, {}, { ok: true, reply: 'pong' }, { ok: false }])(
    'rejects %j',
    (value) => {
      expect(isPingResult(value)).toBe(false);
    },
  );
});

describe('isEngineInfo', () => {
  it('accepts version strings', () => {
    expect(isEngineInfo({ appVersion: '0.0.1', juceVersion: 'JUCE v9.0.7' })).toBe(true);
  });

  it('rejects missing fields', () => {
    expect(isEngineInfo({ appVersion: '0.0.1' })).toBe(false);
  });
});

const readyKit = {
  status: 'ready',
  kitName: 'Rock Kit',
  progress: 1,
  availableNotes: [36, 38],
  warnings: ['kit.sfz:3: unsupported opcode'],
  error: '',
};

describe('isKitState', () => {
  it.each(['idle', 'loading', 'ready', 'error'])('accepts the status %s', (status) => {
    expect(isKitState({ ...readyKit, status })).toBe(true);
  });

  it.each([
    null,
    {},
    { ...readyKit, status: 'done' },
    { ...readyKit, kitName: 3 },
    { ...readyKit, progress: '1' },
    { ...readyKit, availableNotes: [36, '38'] },
    { ...readyKit, availableNotes: 36 },
    { ...readyKit, warnings: [1] },
    { ...readyKit, error: null },
  ])('rejects %j', (value) => {
    expect(isKitState(value)).toBe(false);
  });
});

describe('isChooseKitResult', () => {
  it.each([
    { ok: true, cancelled: false },
    { ok: true, cancelled: true },
    { ok: false, error: 'busy' },
  ])('accepts %j', (value) => {
    expect(isChooseKitResult(value)).toBe(true);
  });

  it.each([null, { ok: true }, { ok: false }, { ok: 'yes', cancelled: false }])(
    'rejects %j',
    (value) => {
      expect(isChooseKitResult(value)).toBe(false);
    },
  );
});

describe('isTriggerPadResult', () => {
  it.each([{ ok: true }, { ok: false, error: 'queue full' }])('accepts %j', (value) => {
    expect(isTriggerPadResult(value)).toBe(true);
  });

  it.each([null, {}, { ok: false }, true])('rejects %j', (value) => {
    expect(isTriggerPadResult(value)).toBe(false);
  });
});
