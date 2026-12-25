import { describe, expect, it } from 'vitest';
import {
  isChooseGrooveResult,
  isChooseKitResult,
  isEngineInfo,
  isGrooveLibrary,
  isGrooveState,
  isImportGroovesResult,
  isKitState,
  isLibraryActionResult,
  isLibraryPreview,
  isPingResult,
  isPlayhead,
  isSongActionResult,
  isReadLibraryGrooveResult,
  isMeters,
  isExportStartResult,
  isExportProgress,
  isExportResult,
  isEngineMixer,
  isProjectInfo,
  isProjectLoaded,
  isProjectStateRequest,
  isMixerActionResult,
  isSaveGrooveResult,
  isSetPatternResult,
  isTransportState,
  isTriggerPadResult,
  isUpdateTransportResult,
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
  padSamples: [],
};

const readyPadSample = {
  note: 36,
  name: 'kick',
  status: 'ready',
  path: '/samples/kick.wav',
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
    { ...readyKit, padSamples: undefined },
    { ...readyKit, padSamples: [{ ...readyPadSample, status: 'gone' }] },
    { ...readyKit, padSamples: [{ ...readyPadSample, note: '36' }] },
    { ...readyKit, padSamples: [{ ...readyPadSample, path: null }] },
  ])('rejects %j', (value) => {
    expect(isKitState(value)).toBe(false);
  });

  it.each(['loading', 'ready', 'missing', 'error'])('accepts a pad sample that is %s', (status) => {
    expect(isKitState({ ...readyKit, padSamples: [{ ...readyPadSample, status }] })).toBe(true);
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

const readyGroove = {
  status: 'ready',
  name: 'Rock 1',
  bars: 2,
  notes: [36, 38, 42],
  warnings: ['tempo changes are ignored'],
  error: '',
  hits: [{ tick: 0, note: 36, velocity: 127 }],
  lengthInTicks: 7680,
  timeSignature: { numerator: 4, denominator: 4 },
  edited: false,
};

describe('isGrooveState', () => {
  it.each(['idle', 'ready', 'error'])('accepts the status %s', (status) => {
    expect(isGrooveState({ ...readyGroove, status })).toBe(true);
  });

  it.each([
    null,
    {},
    { ...readyGroove, status: 'loading' },
    { ...readyGroove, name: 1 },
    { ...readyGroove, bars: '2' },
    { ...readyGroove, notes: ['36'] },
    { ...readyGroove, warnings: 'none' },
    { ...readyGroove, error: undefined },
    { ...readyGroove, hits: [{ tick: 0, note: 36 }] },
    { ...readyGroove, lengthInTicks: '7680' },
    { ...readyGroove, timeSignature: undefined },
    { ...readyGroove, edited: 'no' },
  ])('rejects %j', (value) => {
    expect(isGrooveState(value)).toBe(false);
  });
});

const transport = {
  playing: false,
  countingIn: false,
  bpm: 120,
  timeSignature: { numerator: 4, denominator: 4 },
  loop: true,
  metronome: true,
  countIn: false,
  grooveVolume: 1,
  metronomeVolume: 0.5,
  humanizeTiming: 0,
  humanizeVelocity: 0.3,
};

describe('isTransportState', () => {
  it('accepts a complete state', () => {
    expect(isTransportState(transport)).toBe(true);
  });

  it.each([
    null,
    { ...transport, playing: 'no' },
    { ...transport, countingIn: undefined },
    { ...transport, bpm: '120' },
    { ...transport, timeSignature: { numerator: 4 } },
    { ...transport, timeSignature: '4/4' },
    { ...transport, loop: 1 },
    { ...transport, metronome: null },
    { ...transport, countIn: 'off' },
    { ...transport, grooveVolume: '1' },
    { ...transport, metronomeVolume: undefined },
    { ...transport, humanizeTiming: '0' },
    { ...transport, humanizeVelocity: undefined },
  ])('rejects %j', (value) => {
    expect(isTransportState(value)).toBe(false);
  });
});

describe('isPlayhead', () => {
  it('accepts a position', () => {
    expect(isPlayhead({ playing: true, countingIn: false, bar: 3, beat: 1, tick: 960 })).toBe(true);
  });

  it.each([
    null,
    { playing: true, countingIn: false, bar: 3, tick: 0 },
    { playing: 'yes', countingIn: false, bar: 3, beat: 1, tick: 0 },
    { playing: true, countingIn: false, bar: '3', beat: 1, tick: 0 },
    { playing: true, countingIn: false, bar: 3, beat: 1 },
  ])('rejects %j', (value) => {
    expect(isPlayhead(value)).toBe(false);
  });
});

describe('isPlayhead with played hits', () => {
  it('accepts the hits played since the last event', () => {
    expect(
      isPlayhead({
        playing: true,
        countingIn: false,
        bar: 3,
        beat: 1,
        tick: 960,
        hits: [{ note: 36, velocity: 100 }],
      }),
    ).toBe(true);
  });

  it.each([
    { playing: true, countingIn: false, bar: 3, beat: 1, tick: 0, hits: 'none' },
    { playing: true, countingIn: false, bar: 3, beat: 1, tick: 0, hits: [{ note: 36 }] },
  ])('rejects %j', (value) => {
    expect(isPlayhead(value)).toBe(false);
  });
});

describe('isSongActionResult', () => {
  it.each([{ ok: true }, { ok: false, error: 'setSong: the clip at bar 2 overlaps' }])(
    'accepts %j',
    (value) => {
      expect(isSongActionResult(value)).toBe(true);
    },
  );

  it.each([null, { ok: false }, { ok: 'yes' }])('rejects %j', (value) => {
    expect(isSongActionResult(value)).toBe(false);
  });
});

describe('isReadLibraryGrooveResult', () => {
  const pattern = {
    name: 'Gallop verse',
    hits: [{ tick: 0, note: 36, velocity: 100 }],
    lengthInTicks: 3840,
    timeSignature: { numerator: 4, denominator: 4 },
  };

  it.each([
    { ok: true, pattern },
    { ok: false, error: 'missing file' },
  ])('accepts %j', (value) => {
    expect(isReadLibraryGrooveResult(value)).toBe(true);
  });

  it.each([
    null,
    { ok: true },
    { ok: true, pattern: { ...pattern, hits: [{ tick: 0 }] } },
    { ok: true, pattern: { ...pattern, name: 3 } },
    { ok: false },
  ])('rejects %j', (value) => {
    expect(isReadLibraryGrooveResult(value)).toBe(false);
  });
});

describe('isChooseGrooveResult', () => {
  it.each([
    { ok: true, cancelled: true },
    { ok: false, error: 'busy' },
  ])('accepts %j', (value) => {
    expect(isChooseGrooveResult(value)).toBe(true);
  });

  it.each([null, { ok: true }, { ok: false }])('rejects %j', (value) => {
    expect(isChooseGrooveResult(value)).toBe(false);
  });
});

describe('isUpdateTransportResult', () => {
  it.each([{ ok: true }, { ok: false, error: 'invalid bpm' }])('accepts %j', (value) => {
    expect(isUpdateTransportResult(value)).toBe(true);
  });

  it.each([null, {}, { ok: false }])('rejects %j', (value) => {
    expect(isUpdateTransportResult(value)).toBe(false);
  });
});

describe('isSetPatternResult', () => {
  it.each([{ ok: true }, { ok: false, error: 'invalid time signature' }])('accepts %j', (value) => {
    expect(isSetPatternResult(value)).toBe(true);
  });

  it.each([null, {}, { ok: false }])('rejects %j', (value) => {
    expect(isSetPatternResult(value)).toBe(false);
  });
});

describe('isSaveGrooveResult', () => {
  it.each([
    { ok: true, cancelled: false },
    { ok: false, error: 'could not write' },
  ])('accepts %j', (value) => {
    expect(isSaveGrooveResult(value)).toBe(true);
  });

  it.each([null, { ok: true }, { ok: false }])('rejects %j', (value) => {
    expect(isSaveGrooveResult(value)).toBe(false);
  });
});

const libraryGroove = {
  id: 'rock-verse-01',
  name: 'Rock verse 1',
  style: 'Rock',
  part: 'Verse',
  bpm: 120,
  timeSignature: { numerator: 4, denominator: 4 },
  bars: 4,
  source: 'magenta',
};

describe('isGrooveLibrary', () => {
  it('accepts a library with grooves and problems', () => {
    expect(isGrooveLibrary({ grooves: [libraryGroove], problems: ['My grooves: broken'] })).toBe(
      true,
    );
  });

  it.each([
    null,
    { grooves: [] },
    { grooves: [{ ...libraryGroove, source: 'web' }], problems: [] },
    { grooves: [{ ...libraryGroove, bpm: '120' }], problems: [] },
    { grooves: [{ ...libraryGroove, timeSignature: '4/4' }], problems: [] },
  ])('rejects %j', (value) => {
    expect(isGrooveLibrary(value)).toBe(false);
  });
});

describe('isLibraryPreview', () => {
  it.each([{ id: 'blast' }, { id: '' }])('accepts %j', (value) => {
    expect(isLibraryPreview(value)).toBe(true);
  });

  it.each([null, {}, { id: 3 }])('rejects %j', (value) => {
    expect(isLibraryPreview(value)).toBe(false);
  });
});

describe('isImportGroovesResult', () => {
  it.each([
    { ok: true, cancelled: false, imported: 2, errors: ['bad.mid: not a groove'] },
    { ok: true, cancelled: true, imported: 0, errors: [] },
    { ok: false, error: 'a file dialog is already open' },
  ])('accepts %j', (value) => {
    expect(isImportGroovesResult(value)).toBe(true);
  });

  it.each([null, { ok: true, cancelled: false }, { ok: true, cancelled: false, imported: 1 }])(
    'rejects %j',
    (value) => {
      expect(isImportGroovesResult(value)).toBe(false);
    },
  );
});

describe('isLibraryActionResult', () => {
  it.each([{ ok: true }, { ok: false, error: 'unknown groove' }])('accepts %j', (value) => {
    expect(isLibraryActionResult(value)).toBe(true);
  });

  it.each([null, {}, { ok: false }])('rejects %j', (value) => {
    expect(isLibraryActionResult(value)).toBe(false);
  });
});

describe('isMeters', () => {
  const channels = [0, 0.5, 0, 0, 0, 0, 0, 0, 0, 1.2];

  it('accepts ten channel peaks, the master and the limiter gain', () => {
    expect(isMeters({ channels, master: 0.9, limiterGain: 0.7 })).toBe(true);
  });

  it.each([
    null,
    { channels: channels.slice(1), master: 0, limiterGain: 1 },
    { channels, master: '0', limiterGain: 1 },
    { channels, master: 0 },
  ])('rejects %j', (value) => {
    expect(isMeters(value)).toBe(false);
  });
});

describe('isMixerActionResult', () => {
  it.each([{ ok: true }, { ok: false, error: 'setMixer: mixer.limiter must be true or false' }])(
    'accepts %j',
    (value) => {
      expect(isMixerActionResult(value)).toBe(true);
    },
  );

  it.each([null, {}, { ok: false }])('rejects %j', (value) => {
    expect(isMixerActionResult(value)).toBe(false);
  });
});

describe('export messages', () => {
  it.each([
    { ok: true, cancelled: false },
    { ok: true, cancelled: true },
    { ok: false, error: 'busy' },
  ])('isExportStartResult accepts %j', (value) => {
    expect(isExportStartResult(value)).toBe(true);
  });

  it.each([null, { ok: true }, { ok: false }])('isExportStartResult rejects %j', (value) => {
    expect(isExportStartResult(value)).toBe(false);
  });

  it('isExportProgress needs a fraction', () => {
    expect(isExportProgress({ fraction: 0.4 })).toBe(true);
    expect(isExportProgress({ fraction: '0.4' })).toBe(false);
  });

  it.each([
    { ok: true, cancelled: false, path: '/music/song.wav' },
    { ok: true, cancelled: true },
    { ok: false, error: 'disk full' },
  ])('isExportResult accepts %j', (value) => {
    expect(isExportResult(value)).toBe(true);
  });

  it.each([null, { ok: true, cancelled: false }, { ok: false }])(
    'isExportResult rejects %j',
    (value) => {
      expect(isExportResult(value)).toBe(false);
    },
  );
});

describe('project messages', () => {
  const channel = { gainDb: 0, pan: 0, mute: false, solo: false };
  const mixer = {
    channels: Array.from({ length: 10 }, () => channel),
    masterGainDb: 0,
    limiter: true,
  };

  it('isEngineMixer needs ten channels, the master and the limiter', () => {
    expect(isEngineMixer(mixer)).toBe(true);
    expect(isEngineMixer({ ...mixer, channels: mixer.channels.slice(1) })).toBe(false);
    expect(isEngineMixer({ ...mixer, limiter: 'on' })).toBe(false);
    expect(
      isEngineMixer({ ...mixer, channels: [...mixer.channels.slice(1), { ...channel, mute: 1 }] }),
    ).toBe(false);
  });

  it('isProjectLoaded accepts a found and a missing kit', () => {
    expect(isProjectLoaded({ ui: {}, mixer, missingKit: null })).toBe(true);
    expect(isProjectLoaded({ ui: {}, mixer })).toBe(true);
    expect(isProjectLoaded({ ui: {}, mixer, missingKit: '/kits/kit.sfz' })).toBe(true);
    expect(isProjectLoaded({ ui: null, mixer, missingKit: null })).toBe(false);
    expect(isProjectLoaded({ ui: {}, mixer, missingKit: 3 })).toBe(false);
  });

  it('isProjectStateRequest and isProjectInfo check their fields', () => {
    expect(isProjectStateRequest({ requestId: 4 })).toBe(true);
    expect(isProjectStateRequest({ requestId: '4' })).toBe(false);
    expect(isProjectInfo({ name: 'Song', path: '', dirty: false })).toBe(true);
    expect(isProjectInfo({ name: 'Song', dirty: false })).toBe(false);
  });
});
