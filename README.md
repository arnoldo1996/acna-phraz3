# ACNA PHRAZ3

Generative audio phrase workstation. Import or record sound-design material, analyse
it, slice it, generate rhythmic phrases from it, mangle them, and export new WAV
phrases (or MIDI).

One audio engine, two interfaces: the same `phraz3` engine and the same UI run inside
the standalone application and the VST3 plug-in.

![Perform view](docs/perform-view.png)

| Source | Layers |
| --- | --- |
| ![Source view](docs/source-view.png) | ![Layer stack](docs/layers-view.png) |

| Perform | Export |
| --- | --- |
| ![Perform view](docs/perform-view.png) | ![Export view](docs/export-view.png) |

| Generate page | Keyboard page | Effects page |
| --- | --- | --- |
| ![Generate page](docs/perform-generate.png) | ![Keyboard page](docs/perform-keyboard.png) | ![Effects page](docs/perform-effects.png) |

![FX buses](docs/fx-buses.png)

---

## Status

**Milestones 1-3 complete, with the core of milestones 4 and 5 already working.**

| Area | State |
| --- | --- |
| JUCE / CMake project, shared engine, standalone + VST3 targets | Done |
| WAV / AIFF / FLAC import, sample-rate conversion, waveform peaks | Done |
| Live input recording (preallocated buffer, no allocation in the callback) | Done |
| Transient, grid, manual, silence, spectral and hybrid slicing | Done |
| YIN pitch detection with confidence, stability and material classification | Done |
| Seeded phrase generation (Euclidean rhythm + Markov slice order + motif repetition + mutation) | Done |
| Step sequencer with per-step pitch, reverse, ratchets and probability | Done |
| Real-time phrase playback, preview audition, master gain, transpose | Done |
| Independent pitch and time: WSOLA stretch + background pitch-shift render cache | Done |
| Per-slice gain, pan and stretch | Done |
| Per-slice FX chain: drive, state-variable filter, bit/rate crush + response curve | Done |
| Reorderable FX chain (click a slot to move it earlier) | Done |
| Two shared send buses: filter/drive (A) and delay/reverb (B), per-slice routing | Done |
| MIDI trigger input: chromatic slice triggering or phrase latch + transpose | Done |
| Output oscilloscope, level meter, draggable slice edges, pitch-contour lane | Done |
| PERFORM workspace: layer constellation, slice lane, waveform sequencer, FEEL rail and Sequence / Generate / Keyboard / Effects deck | Done |
| Four-slot loop layer stack with tempo + key detection and automatic beat/key matching | Done |
| Guide root + scale, one-click RANDOMIZE, and pattern undo / redo | Done |
| On-screen playable keyboard mapping every slice to C1 upward | Done |
| Triplet / 32nd grids, grid snapping, half and double time | Done |
| RMS and fixed-count slicing, slice split, per-slice fade and stretch | Done |
| One-click ROLL with curated rhythm cells, step locks and lock-aware mutate | Done |
| Feel macros: Chance, Nudge, Random Pitch, Tighten | Done |
| WAV export (16/24/32-bit float), normalisation, batch variation bank, MIDI export | Done |
| Drag a rendered phrase straight into the DAW | Done |
| Self-contained `.phraz3p` presets (project JSON + embedded audio) | Done |
| DAW input passthrough and input monitoring | Done |
| VST3 host app for loading the plug-in like a DAW | Done |
| `.phraz3` project save/load, plug-in state in the host project | Done |
| Sample library, granular engine, spectral resynthesis | Planned |

Pitch is switchable: **VARISPEED** links pitch and duration like a classic sampler,
while **PRESERVE DURATION** renders pitched copies in the background with an in-house
WSOLA engine, so a step can move from F to G without changing its length. Slice
stretch changes duration without moving pitch.

---

## The plug-in

The VST3 runs the same engine and editor as the standalone app. Load it in any host,
or use the bundled `PHRAZ3 Plugin Host` (a minimal VST3 host that exists so the
plug-in path can be exercised and screenshotted).

| Plug-in PERFORM page |
| --- |
| ![Plug-in perform view](docs/plugin-perform.png) |

MIDI input works two ways, selected in SOURCE -> **MIDI TRIG**:

- **SLICES** - notes from C1 upward trigger the matching slice chromatically.
- **PHRASE** - note-on starts the phrase and transposes it by the distance from C4;
  note-off stops it.

The plug-in also monitors its DAW input at a user gain, records that input, and keeps
the whole session in host state.

---

## Workflow parity notes

PHRAZ3 is not a clone; the slice-and-sequence workflow borrows from the Superslicer
approach and takes it in a different direction:

| Superslicer idea | PHRAZ3 implementation |
| --- | --- |
| Transient / RMS / grid / fixed-count slicing | All four, plus silence, spectral, hybrid and manual |
| One-click sequencing | `ROLL` applies one of eight hand-built rhythm cells, re-picked slices and pitches |
| Lock and re-roll | `Ctrl`-click a step to lock it; ROLL and MUTATE leave locked steps untouched |
| Per-slice ratchet / repitch / split / fade | Per-step ratchets and pitch, slice split, fade-in, stretch with pitch preserved |
| Two effects buses | Shared bus A (filter + drive) and bus B (tempo-synced delay + reverb), per-slice DRY/A/B routing in DESIGN |
| Feel controls | Chance, Nudge, Random Pitch and Tighten macros in the always-visible FEEL rail |
| Playable slice instrument | MIDI SLICES mode maps C1 upward chromatically, mirrored by the on-screen KEYBOARD page |
| Multi-loop layering | Four LOOP LAYERS slots, offline tempo/key detection and automatic beat/key matching, mixed into the source |
| Slice constellation | Four orbital layer nodes with radial waveforms, drag-and-drop loading and per-layer gain trim |
| Guide / randomise / undo | Root + scale GUIDE, one-click RANDOMIZE, and UNDO / REDO for pattern edits |
| Drag to DAW | Drag straight from PERFORM, or export WAV/MIDI and batch banks from EXPORT |
| Preset sharing | `.phraz3p` packages the project and its audio in one file |

---

## Build

Requirements:

- Windows 10/11 with Visual Studio 2022 (Desktop C++ workload) or Build Tools
- CMake 3.22+
- Git (JUCE is a submodule at `external/JUCE`, pinned to 8.0.9)

```powershell
git submodule update --init --recursive

cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

Or with the bundled CMake inside Visual Studio Build Tools:

```powershell
& "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" -S . -B build -G "Visual Studio 17 2022" -A x64
& "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" --build build --config Release
```

Artifacts:

- `build/PHRAZ3Standalone_artefacts/Release/ACNA PHRAZ3.exe`
- `build/PHRAZ3_artefacts/Release/VST3/ACNA PHRAZ3.vst3`
- `build/PHRAZ3PluginHost_artefacts/Release/PHRAZ3 Plugin Host.exe` (loads the VST3)

Build only part of it:

```powershell
cmake --build build --config Release --target PHRAZ3Tests      # headless tests
cmake --build build --config Release --target PHRAZ3PluginHost # plug-in host only
cmake -S . -B build -DPHRAZ3_BUILD_APPS=OFF                    # engine + tests only
```

## Run

```powershell
# Empty session
".\build\PHRAZ3Standalone_artefacts\Release\ACNA PHRAZ3.exe"

# Load the built-in demo material, sliced and phrased
".\build\PHRAZ3Standalone_artefacts\Release\ACNA PHRAZ3.exe" --demo

# Demo with the layer stack populated (two analysed loops)
".\build\PHRAZ3Standalone_artefacts\Release\ACNA PHRAZ3.exe" --demo --layers --tab=layers

# Jump straight to a PERFORM sub-page (sequence, generate, keyboard, effects)
".\build\PHRAZ3Standalone_artefacts\Release\ACNA PHRAZ3.exe" --demo --tab=perform --page=keyboard

# Open a file (or a .phraz3 project) on launch
".\build\PHRAZ3Standalone_artefacts\Release\ACNA PHRAZ3.exe" "C:\samples\session.wav"

# Open the bus rack directly
".\build\PHRAZ3Standalone_artefacts\Release\ACNA PHRAZ3.exe" --demo --tab=fx

# Load the built plug-in through the VST3 host
".\build\PHRAZ3PluginHost_artefacts\Release\PHRAZ3 Plugin Host.exe"
```

Or press **LOAD DEMO PHRASE** in the SOURCE tab.

## Test

```powershell
cd build/PHRAZ3Tests_artefacts/Release
.\PHRAZ3Tests.exe                 # all tests
.\PHRAZ3Tests.exe generation      # filter by name
```

`ctest --test-dir build -C Release` also works.

**75 tests currently cover:** import/resampling (including pitch accuracy across rates),
recording, transport maths, transient, spectral and RMS onset detection, YIN on sine
and harmonic bass material, all slicing modes including triplets and fixed counts,
minimum slice length, slice splitting, generator determinism and seed reproducibility,
density, repetition, mutation, Euclidean patterns, locked-step-aware roll and mutate,
feel macros (tighten and chance), phrase rendering, WAV validity, batch export, MIDI
note/tempo writing, MIDI mapping (slice and phrase modes), project JSON round-trip
(pitch mode, phrase rate, slice stretch, routing, bus settings, feel and locks),
self-contained preset round-trip with embedded audio, tempo detection on a click
track, key detection on a major triad, four-loop beat/key matching and mix rendering,
scale-root pitch transposition, WSOLA stretch quality, pitch shift up/down with
duration held, filter/drive response, FX chain ordering, bus A filtering and bus B
tails, phrase-rate timing, variant cache queueing and reuse, variant-aware playback,
real-time player stop behaviour, preserve-mode rendering, and a full
import -> slice -> generate -> audition -> export -> re-import pipeline.

---

## Architecture

```
engine/                     shared, UI-free audio engine
  audio/                    AudioSource, SourceManager, LayerStack, Recorder, Transport, DemoMaterial
  analysis/                 TransientDetector, PitchDetector (YIN), SpectralAnalyzer, TempoKeyDetector
  slicing/                  Slice, Slicer, SliceManager
  generation/               Pattern, PhraseGenerator, EuclideanGenerator, MarkovGenerator, Random
  manipulation/             TimeStretcher (WSOLA), SliceRenderCache, VariantRenderCache
  playback/                 Voice (per-slice FX), PhrasePlayer, MidiControl, BusProcessor
  export/                   AudioRenderer, MidiExporter
  project/                  ProjectState (versioned JSON), PresetManager (.phraz3p)
ui/                         shared JUCE interface (AppState, MainComponent, scope/meter, views)
apps/standalone/            desktop entry point + audio device/MIDI handling
apps/plugin/                VST3 processor + editor
apps/pluginhost/            minimal VST3 host used to load and screenshot the plug-in
tests/                      headless test suite
```

### Real-time rules

The audio thread (`PhrasePlayer::process`) never allocates, locks, or touches files:

- voices, snapshots and preview queues are fixed-size and preallocated
- the message thread edits a model and publishes immutable snapshots; the audio
  thread claims a snapshot and the writer is forbidden from touching the claimed
  buffer, so a publish can never tear a snapshot that is being played
- pitched / stretched variants are rendered on a background worker and published as
  immutable entries; the audio thread only ever reads finished buffers, and never
  waits for a render
- per-slice FX runs inside each voice, so parameter changes are immediate and never
  require a re-render
- MIDI triggering writes into a small lock-free queue that the audio thread consumes
- the oscilloscope reads a lock-free ring buffer that the player writes to
- analysis, slicing, pitch detection, stretching and rendering all run off the audio thread
- all randomness is seeded, so a phrase is exactly reproducible from its seed

### Data model

`ProjectState` is versioned JSON. Slices reference a source by path and sample range;
nothing is destructively edited. The plug-in stores the same document in host state,
so reopening a DAW project restores the source, slices, pattern, seed and settings.

---

## Controls

| Where | Action |
| --- | --- |
| PERFORM | Performance surface: layer constellation (drag loops onto orbits, wheel trims gain), slice lane, sequence strip, FEEL/output rail; bottom deck switches between Sequence, Generate, Keyboard and Effects; DRAG TO DAW, RANDOMIZE, SAVE PRESET and UNDO/REDO live in the header |
| SOURCE | Import, record, monitor input, MIDI trigger mode, open/save project, save/load `.phraz3p` presets, drag & drop audio |
| LAYERS | Load up to four loops, detect BPM/key, `AUTO MATCH` to the project, then `MIX TO SOURCE` |
| SLICE | Mode (transient, RMS, grid, fixed count, ...), grid + snap, slice, audition, split; drag a slice edge to trim, drag empty space in MANUAL mode to add |
| DESIGN | Master gain, transpose, varispeed vs preserve pitch, per-slice gain/pan/stretch, DRY/A/B routing, and the drive -> filter -> crush chain (click 1/2/3 to reorder) |
| FX | Shared bus A (filter/drive) and bus B (delay/reverb) |
| EXPORT | Render one phrase, a variation bank or MIDI, or drag the rendered phrase into the DAW |

Batch files follow `ACNA_PHRAZ3_140BPM_PHRASE_001.wav`.

---

## Known limits (deliberate for this milestone)

- Sources are held in RAM; a 10-minute stereo file is around 230 MB.
- Preserve-duration variants render on a background thread; the first time a
  (slice, pitch) pair is used the step plays varispeed until its variant is ready,
  then upgrades silently.
- MIDI phrase mode is hold-to-play: any note-off stops the phrase. There is no MIDI
  learn or CC mapping yet.
- One three-effect chain per slice; the order is editable but the effect set is fixed.
- Bus A and B are fixed effect types (filter/drive, delay/reverb), not reorderable racks.
- Feel macros are global performance controls; they are not modulatable per step.
- The layer stack is a session scratchpad: it is not written into project or preset
  files yet. `MIX TO SOURCE` renders it into the source so the result can be saved.
- Tempo/key analysis runs synchronously when a loop is loaded; very long loops briefly
  block the message thread.
- No bundled sample library yet.
- The bundled host is a development/demo tool, not a DAW replacement.
- WSOLA is strong on tonal and percussive slices but is not a spectral phase vocoder;
  extreme stretches (>3x) will smear. Varispeed stays available for character.

JUCE is used under its own licence terms; review them before distributing binaries.
