# Groove attribution

## Magenta Groove MIDI Dataset

The clips with `"source": "magenta"` in `library.json` (files `midi/rock-*.mid` and `midi/punk-*.mid`) are cut from the **Groove MIDI Dataset** by Google LLC, licensed under [Creative Commons Attribution 4.0 International (CC BY 4.0)](https://creativecommons.org/licenses/by/4.0/).

- Dataset: https://magenta.tensorflow.org/datasets/groove
- Paper: Jon Gillick, Adam Roberts, Jesse Engel, Douglas Eck and David Bamman. "Learning to Groove with Inverse Sequence Transformations." International Conference on Machine Learning (ICML), 2019.

**Changes:** we chose rock and punk performances in 4/4, cut beats into 4-bar loops and fills into 1-bar pieces, mapped the Roland TD-11 notes to twelve General MIDI drum notes, and dropped the hi-hat pedal controller. The timing and velocities are unchanged. Each clip's `origin` field in `library.json` names the performance it comes from; `magenta/curation.json` lists the bars.

## Own grooves

The clips with `"source": "own"` (the metal grooves) are written for this project in `metal/*.groove` and are part of it under the GNU Affero General Public License v3.0, like the rest of the repository.

## Rebuilding

```sh
cmake --build build/debug --target GrooveTool
build/debug/engine/tools/GrooveTool grooves kits/magenta/groove-v1.0.0-midionly.zip
```

The dataset zip (`groove-v1.0.0-midionly.zip`, 3.1 MB) is downloaded from the dataset page into `kits/magenta/`, which git ignores. The tool checks its SHA-256 against `magenta/curation.json`. Without clips in the curation list, the zip is not needed.
