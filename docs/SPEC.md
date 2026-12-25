# Product Spec

## Vision

A free, open-source drum computer that gives guitarists, bassists and songwriters realistic rock and metal drums without buying EZdrummer, Superior Drummer or Bogren Digital.

## Target users

- Guitarists and bassists who want a drummer to practise and jam with
- Songwriters who sketch and arrange songs and need drum tracks
- Hobby producers who program their own beats

## Use cases

1. **Practise / jam:** pick a groove, set the tempo, loop it, play along.
2. **Beat programming:** build or edit a drum pattern in a grid with per-hit velocity.
3. **Songwriting / arrangement:** assemble grooves and fills into a song structure (intro, verse, chorus, fill …) and export it.

## Product shape

- **Standalone desktop app** for **macOS and Windows**. No DAW plugin in the MVP. The architecture must not prevent adding a plugin build later.
- **Sound focus:** acoustic rock/metal drum kit, including fast double bass and blast beats.
- **Samples are not shipped.** Users load their own kits in **SFZ** format. Kit pieces map to the **General MIDI drum map**.
- **Grooves are shipped** (a curated subset of the Magenta Groove MIDI Dataset, CC BY 4.0, plus our own metal grooves), and users can **import MIDI files**.
- **Open source** under **AGPLv3**.

## MVP features

| Area | Requirement |
|---|---|
| Sampler | Load an SFZ kit (drum-relevant subset): velocity layers, round-robin, choke groups (hi-hat open/closed/pedal), per-region volume. Kit pieces: kick, snare, 3 toms, hi-hat, 2 crashes, ride, china (as provided by the kit). Put a single sample file (WAV, AIFF, FLAC) on any pad, replacing the kit's sound for it or playing without a kit. |
| Transport | Play, stop, loop, BPM, time signature, metronome. |
| Pattern editor | Drum grid, per-hit velocity, **humanize** (subtle timing and velocity variation). |
| Groove library | Browse by style and song part, preview in tempo, MIDI import. |
| Song arranger | Timeline with drag & drop of grooves, plays a whole song. |
| Mixer | Volume, pan, mute, solo per kit piece, master volume. |
| Export | Stereo WAV (offline render, faster than real time) and MIDI file. |
| Projects | Save and load projects (JSON). |

## Non-goals for the MVP

- Multi-mic mixing (close/overhead/room) and per-track export
- Built-in effects (EQ, compression, reverb)
- Several kits at once, taking single kit pieces out of another SFZ kit (single sample files on a pad are in)
- Configuring the kit layout, such as two kicks or four toms with a sample each (after the MVP)
- Live MIDI input from pads or e-drums
- Tap-to-find grooves
- VST3/AU/AAX plugin build
- Shipping sample libraries

## Quality bar

- No audible dropouts or timing drift during playback at common buffer sizes.
- Exported WAV sounds identical to playback.
- Exported MIDI imports cleanly into common DAWs.
