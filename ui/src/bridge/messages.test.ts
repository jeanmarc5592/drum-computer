import { describe, expect, it } from 'vitest';
import { isEngineInfo, isPingResult } from './messages';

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
