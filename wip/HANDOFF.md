# Handoff prompt: finish the Planets synthesizer

Copy everything below the line into the other AI.

---

You are taking over an unfinished software project. Read this whole prompt before you change anything, then work through the task list at the end in order. Work autonomously; don't stop to ask unless something here is genuinely contradictory.

## 1. The project

**Planets** is a JUCE 9 / C++17 synthesizer plugin (VST3 instrument), Windows first. Repository: `HenokHabtamu-72/PXF` on GitHub. **All current work is on branch `claude/gifted-ptolemy-rsd06e`** (pushed and up to date). Check that branch out and keep developing on it; `main` still holds an old, unrelated project and gets replaced by this branch at the very end.

## 2. What the owner asked for (condensed from their messages)

- A synth called Planets: 4 oscillators, 3 filters, features in the spirit of Serum 2 but with more knobs and more effects. Granular available in every oscillator. Additive, subtractive and FM synthesis; analog and digital sounds. **Low CPU.**
- Two systems in one UI: **sound design** (tabs Osc, Filter, Mod, Matrix, FX, Global) and **visuals** ("Cosmos": 3D-rendered rotating planets, 33 worlds, 25 colour finishes). Keyboard with pitch and mod wheels at the bottom.
- **200+ factory presets, no weak ones**: every preset musical, with lots of modulation movement, in 8 categories: Arps, Basses, Synths, Keys, Plucks, Leads, FX, Textures. Category selector, user presets, favourites (stars), **hover a preset to hear it** (no double-click).
- A premium, hardware-style UI that does not look generic. This is **done**; keep new UI consistent with it (rules in section 6).
- Eight "next-generation" feature families: (1) physical/material modal synthesis, (2) spectral resynthesis, (3) stateful resonance and acoustic memory, (4) chaotic/nonlinear synthesis, (5) timbre morphing, (6) sound-to-patch discovery, (7) advanced modulation, (8) preset evolution. Technical rules: CPU only, real-time safe (no allocation, locks, file IO or logging on the audio thread), parameter smoothing, anti-aliasing, efficient polyphony, keep every existing feature working. Don't add features for quantity; each must create a genuinely new sound or workflow, integrated into the existing engines.
- **Deliverable:** compile the Windows VST3 and commit the bundle into the repo so the owner can drag `Planets.vst3` into `C:\Program Files\Common Files\VST3` and load it in FL Studio. No "it doesn't compile" or "it won't load" outcomes.
- **README:** illustrative (images), minimal text, describe only what the plugin can do (never how it was made), and present a concept/inspiration around the planets that makes the plugin feel unique to sound designers.
- **Merge to `main`** at the end.
- **Authorship:** every commit authored as `HenokHabtamu-72 <henokonit@gmail.com>`, e.g. `git -c user.name="HenokHabtamu-72" -c user.email="henokonit@gmail.com" commit ...`. No co-author trailers, no AI tool names in commits, README, code or comments.
- Don't bundle Xfer/Serum content. The owner's Serum wavetable folder couldn't be read, so the plugin must offer WAV wavetable import (Serum-style 2048-sample frames) instead.

## 3. Current state (tip of `claude/gifted-ptolemy-rsd06e`)

Done and merged on the branch:

- Engine: 4 oscillators with engines Wavetable, Analog, FM, Additive, Granular, **Modal** (12 materials, 8 exciters, coupled second body), sub, noise; 3 filters with routing; 18 reorderable effects; 4 envelopes, 8 LFOs (incl. chaotic types Drift/Lorenz/Rossler/Brownian/Markov/Evolve), 4 "orbit" modulators, gravity pair (Thomas attractor), 2 motion-recorder lanes, follower, energy and interval sources, macro modulation, audio-rate filter FM, a modulation matrix, arpeggiator; **shared resonant body with note memory** (global, after the voice sum).
- UI: hardware-console redesign (rendered metal knobs with printed tick scales, Geist fonts, recessed display wells, LED keys, patch-socket mod sources, 25 finishes). Cosmos view restyled. **Preset browser** with category tabs, search, world filter, favourites, user presets (save/rename/delete), hover audition (`Source/presets/PreviewPlayer.*`), and a "lens" showing the hovered preset's planet.
- A crash when the host unloads the plugin was fixed (UI fonts and image caches are freed when the last editor closes). pluginval passes at strictness 5 on Linux.
- Presets: **79** (30 basses + 27 leads from the preset kit, 11 modal/body showcase presets, 10 modulation showcase presets, Init). Levelled to one loudness target.
- Windows CI: `.github/workflows/build.yml` builds `Planets_VST3` on `windows-latest` with MSVC and a static runtime, uploads the artifact `Planets-VST3-Windows` and runs pluginval in-process.
- `docs/images/worlds.png`: a labelled atlas of all 33 planets for the README.

Not done (your job, section 7): the remaining ~125+ presets, the Chaos and Spectral oscillator engines with wavetable/audio import and timbre morphing, the Lab tab (preset evolution, sound-to-patch, motion/generator panels), committing the Windows VST3 bundle, the README, removing `wip/`, merging to `main`.

`wip/` holds unfinished material and notes from earlier work: `wip/spectral-chaos/` (a calibrated header of chaotic systems, `ChaosSystems.h`, a `SpectralSource.h` sketch, a draft of parameter registration and the plan in `NOTES.md`) and `wip/notes/*.md` (running logs of the physical, modulation and preset work). Use what's useful, then delete `wip/` before merging to `main`.

## 4. Build and verify

Linux is the fast loop (needs cmake, ninja, a C++17 compiler, X11/freetype dev headers, `xvfb-run` for screenshots):

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DPLANETS_BUILD_TOOLS=ON -DPLANETS_FORMATS=VST3
cmake --build build --target planets_render -j4
```

JUCE 9.0.7 is fetched automatically (or pass `-DPLANETS_JUCE_PATH=/path/to/JUCE`). Re-run the configure step after adding source files (sources are globbed). `planets_render` (in `build/planets_render_artefacts/Release/`) is the verification tool:

- `list`, `params`: presets and the parameter registry.
- `analyze [dir] [filter]`: renders every preset (or a filter / `#N` index) and prints peak, RMS, K-weighted loudness, spectral centroid, movement, stereo correlation, CPU, DC and tail, with flags (HOT, CLIP, DC, STATIC, QUIET, RUNAWAY). Aim for no flags except `STATIC` on Init.
- `wav [dir] [filter]`: renders presets to WAV files to listen to.
- `bench [presetIndex]`: CPU for an 8-voice chord (keep it low; the modal presets are around 5% of one core).
- `shot <dir> <presetIndex> [themeIndex] [scale]` (run under `xvfb-run -a`): screenshots of every view (0 Osc, 1 Filter, 2 Mod, 3 Matrix, 4 FX, 5 Global, 6 Cosmos, 7 Browser). Look at them after every UI change.
- `preview`, `planets <dir> <diameter>`, `knobs <out.png>`, `modalscan`: browser audition check, planet renders, knob sheet, modal level table.

Plugin validation on Linux: build `Planets_VST3`, then run pluginval (`github.com/Tracktion/pluginval` releases) with `--strictness-level 5 --validate-in-process --validate build/Planets_artefacts/Release/VST3/Planets.vst3`; it must print SUCCESS and exit 0.

Windows: push the branch and the workflow runs. Read results with the GitHub API (`gh api repos/HenokHabtamu-72/PXF/actions/runs?branch=claude/gifted-ptolemy-rsd06e`) and download the artifact (`gh run download <run-id> -n Planets-VST3-Windows`, or the artifacts API). MSVC must compile cleanly: no VLAs, no GCC-only extensions, no `M_PI` (use `juce::MathConstants`), qualify `juce::` names.

## 5. Code map

- `Source/PluginProcessor.*`: processor, state save/load, preview player mixing.
- `Source/PluginEditor.*`: main window (`MainView`): header (wordmark, Synth/Cosmos switch, tabs, preset display), page area, macro row, mod-source jack strip, keyboard with wheels. Tabs are `kNumTabs`/`kTabNames`. The editor destructor frees UI caches when the last editor closes; any new static image or font cache must be freed there too.
- `Source/engine/`: `Params.*` (registry; parameter IDs are permanent, append only), `SynthEngine.*` (voices, routing), `Oscillator.*`, `Granular.*`, `Wavetables.*` (procedural table bank), `Filters.*`, `ModMatrix.h`, `Modulators.h`, `ModulationEngine.*`, `PhysicalEngine.*` (modal + body), `SpectralEngine.*` (hooks only so far), and the per-module parameter files `PhysicalParams.*`, `SpectralParams.*`, `ModulationParams.*`. The engine enum already reserves `engModal = 5`, `engChaos = 6`, `engSpectral = 7`.
- `Source/fx/`: the effect chain.
- `Source/presets/`: `Presets.*` (preset model, user folder), `FactoryPresets.cpp` (generated, see below), `FactoryPresets{Physical,Modulation,Spectral}.cpp` (hand-written showcase presets hooked into the factory list), `HeadlessSynth.*` (offline engine for renders), `PreviewPlayer.*` (hover audition), `Favorites.*`.
- `Source/ui/`: `Widgets.*` (look and feel and every shared control), `Theme.*` (25 finishes, fonts, `sentenceCase`), `KnobRenderer.*`, `Pages.*` (the six synth pages; `OscPage` already has empty control slots `d.chaos` and `d.spec` for the new engines), `ModalView.cpp`, `BodyView.*`, `Browser.*`, `Cosmos.*`.
- `Source/planets/`: planet catalogue and the CPU planet renderer.
- `tools/`: `RenderTool.cpp` (planets_render), the preset kit (below).

## 6. Rules to keep

- Real-time safety: nothing on the audio thread may allocate, lock, log or touch files. Preallocate in `prepareToPlay`. Analysis, rendering and optimisation run on background threads and hand results over with atomics or lock-free FIFOs.
- CPU: compare `bench` before and after each engine change. Smooth parameters, avoid aliasing (oversample or band-limit nonlinear and chaotic oscillators), keep everything denormal-safe and NaN-guarded.
- Parameters: append only, never rename or reorder IDs or mod-source indices (saved songs and presets depend on them).
- UI design system (use `Source/ui/Widgets.h`; don't restyle the shared widgets): `drawPanel` (printed hairline outline with a sentence-case title), `drawWell` (recessed dark display) with `wellText`/`wellDim`/`wellGrid` for anything drawn inside it, `drawLed`, `ButtonStyle` (key, led, tab, segment, icon), `Knob`, `ChoiceBox`, `Switch`, `ModChip`, fonts `Fonts::ui/regular/mono/title`. Labels in sentence case (`sentenceCase()`), never all caps. Traces and graphs in `theme().accent2`; the accent colour only for small active marks. No glows, no gradient text. Check light finishes too (themes 3 Europa Ice, 18 Cosmic Latte, 10 Lunar Grey).
- Presets: one common loudness target (the generator's levelling), no clipping, no DC, real movement, macros 1 to 4 named by what they do, a mod-wheel route, an evocative name and a fitting planet.

## 7. Tasks, in order

1. **Presets to at least 200, aiming for ~220.** The kit: `tools/presetkit.py` (helpers such as `new`, `osc`, `filt`, `amp`, `env`, `orbit`, `vibrato`, `expr`, `chorus`, `echo`, `space`, `mono`, `p.m(...)` routes, `p.macro(...)`), category modules `tools/presets_basses.py` and `tools/presets_leads.py` as style references, and `tools/gen_presets.py`, which validates every value against the registry and writes `Source/presets/FactoryPresets.cpp`. Write `tools/presets_synths.py`, `presets_keys.py`, `presets_plucks.py`, `presets_arps.py`, `presets_textures.py` and `presets_fx.py` (about 25 each; the module names are already listed in `gen_presets.py`). Use every engine (wavetable, analog, FM, additive, granular, modal), the filters, the effect chain, orbits, chaotic LFOs, motion lanes and the resonant body; mix analog and digital characters. Loop: `planets_render params > params.txt` (the kit reads it via `PLANETS_PARAMS`), `python3 tools/gen_presets.py`, rebuild, `planets_render analyze > analyze.txt`, `python3 tools/gen_presets.py --level analyze.txt`, regenerate, rebuild, re-analyze until nothing is flagged; `--stats` prints counts per category. Listen to a sample with `wav`. Commit after each category.
2. **Chaos engine (`engChaos`)**: pitch-tracked chaotic oscillators (Lorenz, Rossler, Chua, driven Duffing, pendulum, logistic map; start from `wip/spectral-chaos/ChaosSystems.h`, which already holds calibrated pitch and level tables), an "order to chaos" control that moves from a stable tone through bifurcations into chaos, coupling and feedback, drive, deterministic vs stochastic; oversampled, DC-blocked, level-normalised, can't blow up. Register parameters in `SpectralParams.*`, render through the hooks in `SpectralEngine.*` and `SynthEngine`, add controls through the `d.chaos` slot in `OscPage` and a phase-portrait display in `OscDisplay`. 8 to 10 showcase presets in `FactoryPresetsSpectral.cpp`.
3. **Spectral engine (`engSpectral`) and import**: partial-based resynthesis (about 64 partials, band-limited per note) from wavetable frames or imported audio analysed on a background thread; partial count, stretch/inharmonicity, shift, odd/even, tilt, rearrangement (spread, mirror, seeded shuffle), transient/sustain balance, frequency-dependent decay and freeze, and an A-to-B morph by matched partials plus smooth low-order spectral envelopes (not a crossfade), with timbre independent of pitch. WAV import (Serum-style 2048-sample frames, honour a `clm ` chunk; any other audio becomes a table by pitch-synchronous slicing) into user table slots usable by the Wavetable and Spectral engines; async file chooser and drag-and-drop onto the oscillator display; persist imported paths in the plugin state. UI through the `d.spec` slot and a partial-bar display. 8 to 10 showcase presets.
4. **Lab tab** (add to `kNumTabs`/`kTabNames`; extend the render tool's `shot` views): **Evolve**: mutate the current sound by an amount and seed while keeping its identity (weight timbral parameters, keep pitch, level and structure), morph between two presets with an A/B slider, generate a family of variations, rank by similarity using `HeadlessSynth` renders and cheap perceptual features; results are normal presets the user can audition and save. **Match**: load an audio file, extract features (pitch, spectral envelope, centroid, amplitude envelope, noisiness, inharmonicity), optimise parameters on a background thread with `HeadlessSynth` renders (multi-resolution spectral plus envelope loss; random search plus coordinate descent or a small CMA-ES), show progress, return several editable candidates, cancellable. **Motion**: arm/record/clear the two motion lanes and show the new generator sources as jacks. Put the logic in `Source/lab/` and the page in `Source/ui/LabPage.*`.
5. **Polish**: screenshot every view on finishes 1, 3, 6, 10, 18 and fix anything inconsistent with section 6 (also the modal controls and the Body panel). Run pluginval on Linux. Check `bench` on the heaviest presets.
6. **Ship**: push, wait for the Windows workflow to go green (it builds and validates), download the `Planets-VST3-Windows` artifact and commit the whole bundle as `Builds/Windows/Planets.vst3/` (the folder, with `Contents/x86_64-win/Planets.vst3` and `Contents/Resources/moduleinfo.json`).
7. **README** (replace the old one entirely): hero screenshot; one-line tagline; the concept (each world is a sound; its moons are modulators that orbit with their own ellipse, tilt and period; gravity couples them; orbital resonance locks them into the ratios real moons keep, like Io, Europa and Ganymede at 1:2:4; when a moon crosses the face of the world an eclipse fires a trigger; the resonant body remembers what you played); a compact engine list; the modulation and Lab features; presets and browser (hover to hear, stars, your own presets); `docs/images/worlds.png`; a strip of finishes; install steps (copy `Builds/Windows/Planets.vst3` into `C:\Program Files\Common Files\VST3`, then in FL Studio use Options > Manage plugins > Find installed plugins). Keep the text short. No build history, no tool names.
8. **Finish**: delete `wip/`, commit, push the branch, then merge it into `main` (the branch is the new project; take its version of every file) and push `main`. Confirm the Windows workflow is green on `main` too.

When you finish, report to the owner in plain words: what's in the build, the preset count per category, where the VST3 is, and anything you could not complete.
