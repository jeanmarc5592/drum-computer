import { afterEach, describe, expect, it } from 'vitest';
import { defaultMixer, updateChannel } from '../features/mixer/mixerModel';
import { useAppStore } from '../store/appStore';
import { FakeBridge } from '../test/fakeBridge';
import { connectEngine, editMixer, flushMixerSync, resetMixer, selectWorkTab } from './engine';

let disconnect: (() => void) | undefined;

afterEach(() => {
  disconnect?.();
  disconnect = undefined;
});

function connect(): FakeBridge {
  const bridge = new FakeBridge();
  disconnect = connectEngine(bridge);
  return bridge;
}

describe('the mixer after the handshake', () => {
  it('sends the default mixer with the limiter on', async () => {
    const bridge = connect();
    await expect.poll(() => bridge.mixers).toEqual([defaultMixer()]);
  });

  it('reports a mixer the engine refuses', async () => {
    const bridge = new FakeBridge();
    bridge.mixerActionResult = { ok: false, error: 'setMixer: bad pan' };
    disconnect = connectEngine(bridge);
    await expect.poll(() => useAppStore.getState().mixerSyncError).toBe('setMixer: bad pan');
  });

  it('stores the meters the engine sends', async () => {
    const bridge = connect();
    await expect.poll(() => bridge.mixers.length).toBe(1);
    const meters = { channels: Array.from({ length: 10 }, () => 0.5), master: 0.7, limiterGain: 1 };
    bridge.emitMeters(meters);
    expect(useAppStore.getState().meters).toEqual(meters);
  });
});

describe('editMixer', () => {
  it('stores changes and sends the mixer once per frame', async () => {
    const bridge = connect();
    await expect.poll(() => bridge.mixers.length).toBe(1);
    editMixer((mixer) => updateChannel(mixer, 0, { gainDb: -3 }));
    editMixer((mixer) => updateChannel(mixer, 1, { mute: true }));
    await flushMixerSync();
    expect(bridge.mixers).toHaveLength(2);
    expect(bridge.mixers[1]?.channels[0]?.gainDb).toBe(-3);
    expect(bridge.mixers[1]?.channels[1]?.mute).toBe(true);
  });

  it('sends nothing when nothing changes', async () => {
    const bridge = connect();
    await expect.poll(() => bridge.mixers.length).toBe(1);
    editMixer((mixer) => mixer);
    await flushMixerSync();
    expect(bridge.mixers).toHaveLength(1);
  });

  it('resets the channels and the master but keeps the limiter switch', async () => {
    const bridge = connect();
    await expect.poll(() => bridge.mixers.length).toBe(1);
    editMixer((mixer) => ({
      ...updateChannel(mixer, 3, { pan: 40 }),
      limiter: false,
      masterGainDb: -6,
    }));
    resetMixer();
    await flushMixerSync();
    expect(useAppStore.getState().mixer).toEqual({ ...defaultMixer(), limiter: false });
  });
});

describe('the Mixer tab', () => {
  it('keeps the play source of the tab before it', async () => {
    const bridge = connect();
    await expect.poll(() => bridge.playSources).toEqual(['pattern']);
    await selectWorkTab('arranger');
    await selectWorkTab('mixer');
    expect(useAppStore.getState().playSource).toBe('song');
    expect(bridge.playSources).toEqual(['pattern', 'song']);
    await selectWorkTab('arranger');
    expect(bridge.playSources).toEqual(['pattern', 'song']);
    await selectWorkTab('mixer');
    await selectWorkTab('editor');
    expect(bridge.playSources).toEqual(['pattern', 'song', 'pattern']);
  });
});
