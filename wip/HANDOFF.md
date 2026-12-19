# Handoff prompt: finish the Planets synthesizer

Copy everything below the line into the other AI.

---

You are taking over an unfinished software project. Read this whole prompt before you change anything, then work through the task list in section 7 in order. Work autonomously; don't stop to ask unless something here is genuinely contradictory.

## 1. The project

**Planets** is a JUCE 9 / C++17 synthesizer plugin (VST3 instrument), Windows first. Repository: `HenokHabtamu-72/PXF` on GitHub. **All current work is on branch `claude/gifted-ptolemy-rsd06e`** (pushed, up to date, tip `2ce6330`). Check that branch out and keep developing on it. `main` still holds an old, unrelated project ("PXF"); it is an ancestor of the branch, so `main` can be fast-forwarded to the branch.

## 2. What the owner asked for (condensed from their messages)

- A synth called Planets: 4 oscillators, 3 filters, features in the spirit of Serum 2 but with more knobs and more effects. Granular available in every oscillator. Additive, subtractive and FM synthesis; analog and digital sounds. **Low CPU.**
- Two systems in one UI: **sound design** (tabs Osc, Filter, Mod, Matrix, FX, Global) and **visuals** ("Cosmos": 3D-rendered rotating planets, 33 worlds, 25 colour finishes). Keyboard with pitch and mod wheels at the bottom.
- **200+ factory presets, no weak ones**: musical, with lots of modulation movement, in 8 categories: Arps, Basses, Synths, Keys, Plucks, Leads, FX, Textures. Category selector, user presets, favourites (stars), **hover a preset to hear it** (no double-click). **Done.**
- A premium, hardware-style UI that does not look generic. **Done**; keep new UI consistent with it (rules in section 6).
- Eight "next-generation" feature families: (1) physical/material modal synthesis, (2) spectral resynthesis, (3) stateful resonance and acoustic memory, (4) chaotic/nonlinear synthesis, (5) timbre morphing, (6) sound-to-patch discovery, (7) advanced modulation, (8) preset evolution. Technical rules: CPU only, real-time safe (no allocation, locks, file IO or logging on the audio thread), parameter smoothing, anti-aliasing, efficient polyphony, keep every existing feature working. Don't add features for quantity; each must create a genuinely new sound or workflow, integrated into the existing engines. Families 1, 3 and 7 are done; 2, 4, 5, 6 and 8 are your job.
- **Deliverable:** the compiled Windows VST3 committed into the repo so the owner can drag `Planets.vst3` into `C:\Program Files\Common Files\VST3` and load it in FL Studio. No "it doesn't compile" or "it won't load" outcomes.
- **README:** illustrative (images), minimal text, describe only what the plugin can do (never how it was made), and present a concept around the planets that makes the plugin feel unique to sound designers.
- **Merge to `main`.**
- **Authorship:** every commit authored as `HenokHabtamu-72 <henokonit@gmail.com>`, e.g. `git -c user.name="HenokHabtamu-72" -c user.email="henokonit@gmail.com" commit ...`. No co-author trailers, no AI tool names in commits, README, code or comments.
- Don't bundle Xfer/Serum content. The owner's local folders (`C:\Users\henok\Desktop\Planets reference` and their Serum 2 `Tables` folder) could not be read from the cloud, so the planets are modelled procedurally and the plugin must offer WAV wavetable import (Serum-style 2048-sample frames) instead of shipping those tables.

## 3. Current state (tip of `claude/gifted-ptolemy-rsd06e`)

Done:

- Engine: 4 oscillators with engines Wavetable, Analog, FM, Additive, Granular, **Modal** (12 materials, 8 exciters, coupled second body), sub, noise; 3 filters with serial/parallel routing; 18 reorderable effects; 4 envelopes, 8 LFOs (incl. chaotic types Drift/Lorenz/Rossler/Brownian/Markov/Evolve), 4 "orbit" modulators with resonance locks and eclipse triggers, gravity pair (chaotic X/Y sources), 2 motion-recorder lanes, follower, energy and interval sources, macro modulation, audio-rate filter FM, a modulation matrix, arpeggiator; **shared resonant body with note memory** (global, after the voice sum).
- UI: hardware-console design (rendered metal knobs with printed tick scales, Geist fonts, recessed display wells, LED keys, patch-socket mod sources, 25 finishes), Cosmos view, **preset browser** (category tabs, search, world filter, favourites, user presets with save/rename/delete, hover audition via `Source/presets/PreviewPlayer.*`, a lens showing the hovered preset's planet).
- **229 factory presets**: Arps 28, Basses 32, Synths 30, Keys 29, Plucks 28, Leads 29, FX 25, Textures 28. Every preset is levelled to one loudness target (K-weighted -13 LU short-term, peaks under -1 dBFS), including the hand-written showcase presets (through a `kTrims` table the generator emits). The full analysis is clean except `STATIC` on Init (by design) and `QUIET` on Geiger Field (sparse clicks, by design). Heaviest preset: about 11% of one core for an 8-voice chord.
- The engine menu lists Chaos and Spectral, but they are **greyed out** because those engines are still stubs: two `setItemEnabled (engChaos + 1, false)` / `setItemEnabled (engSpectral + 1, false)` lines in the `OscPage` constructor in `Source/ui/Pages.cpp`. Delete each line when its engine works. (Don't remove menu items instead: the combo-box parameter attachment maps by item position.)
- Windows CI: `.github/workflows/build.yml` builds `Planets_VST3` on `windows-latest` with MSVC and a static runtime, uploads the artifact `Planets-VST3-Windows` (kept 30 days) and runs pluginval in-process at strictness 5. **Latest run 50058685636 on `2ce6330` is green.** `paths-ignore` skips `**.md`, `docs/**`, `Builds/**`; a new push cancels the running build of the same branch.
- `docs/images/worlds.png`: labelled atlas of all 33 planets.

Not done: the Windows VST3 bundle in the repo, the README (the current `README.md` describes the old PXF project and must be replaced entirely), the Chaos and Spectral engines with wavetable/audio import and timbre morphing, the Lab tab (preset evolution, sound-to-patch), removing `wip/`, merging to `main`.

`wip/` holds drafts: `wip/spectral-chaos/ChaosSystems.h` (Lorenz, Rossler, Chua, driven Duffing, pendulum, logistic map; RK4 step; calibrated pitch and level tables; ready to use), `wip/spectral-chaos/SpectralSource.h` (analysed-source data model: partial frames plus a compact spectral-envelope "latent" with interpolation), `wip/spectral-chaos/SpectralParams.{h,cpp}` (draft registration: per oscillator 9 `ch_*` chaos and 17 `sp_*` spectral parameters), `SpectralParams.patch`, `NOTES.md` (the plan), and `wip/notes/*.md` (logs of earlier work). After you delete `wip/`, every file stays readable from history, e.g. `git show 2ce6330:wip/spectral-chaos/SpectralParams.cpp`.

## 4. Build and verify

Linux is the fast loop (needs cmake, ninja, a C++17 compiler, X11/freetype/ALSA dev headers, `xvfb-run` for screenshots):

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DPLANETS_BUILD_TOOLS=ON -DPLANETS_FORMATS=VST3
cmake --build build --target planets_render -j4
```

JUCE 9.0.7 is fetched automatically (or pass `-DPLANETS_JUCE_PATH=/path/to/JUCE`). Re-run the configure step after adding source files (sources are globbed). `planets_render` (in `build/planets_render_artefacts/Release/`) is the verification tool:

- `list`, `params`: presets and the parameter registry.
- `analyze [dir] [filter|#N]`: renders presets with a per-category test phrase and prints peak, RMS, K-weighted loudness, centroid, movement, stereo correlation, CPU, DC and tail, with flags (HOT, QUIET, DC, STATIC, RUNAWAY, NAN). Aim for no flags.
- `wav <dir> [filter]`: renders presets to WAV plus a spectrogram PNG. Listen and look.
- `bench [presetIndex]`: CPU for an 8-voice chord. Keep it low.
- `shot <dir> <presetIndex> [themeIndex] [scale]` (run under `xvfb-run -a`): screenshots of every view (0 Osc, 1 Filter, 2 Mod, 3 Matrix, 4 FX, 5 Global, 6 Cosmos, 7 Browser). Look at them after every UI change. Preset 58 (Saturn Rings Pad) with theme 0 makes good README images.
- `preview`, `planets <dir> <diameter>`, `knobs <out.png>`, `modalscan`: browser audition check, planet renders, knob sheet, modal level table.

Presets: designed in `tools/presets_<category>.py` with the kit `tools/presetkit.py`; `tools/gen_presets.py` validates every value against the registry (`planets_render params > params.txt`, read via `PLANETS_PARAMS`) and writes `Source/presets/FactoryPresets.cpp`. Loudness loop: `python3 tools/gen_presets.py --analyze out.txt --all`, then `python3 tools/gen_presets.py --level out.txt`, regenerate, rebuild, repeat until nothing is flagged (2 to 4 passes; the safety limiter hides true peaks, so one pass under-corrects). `--stats` prints counts per category. Hand-written presets in `Source/presets/FactoryPresets{Physical,Modulation,Spectral}.cpp` are levelled by the same loop through `kTrims`.

Plugin validation on Linux: build `Planets_VST3`, then run pluginval (`github.com/Tracktion/pluginval` releases) with `--strictness-level 5 --validate-in-process --timeout-ms 300000 --validate build/Planets_artefacts/Release/VST3/Planets.vst3`; it must exit 0.

Windows: push the branch and the workflow runs. Read results with `gh api "repos/HenokHabtamu-72/PXF/actions/runs?branch=claude/gifted-ptolemy-rsd06e&per_page=5"`, list artifacts with `gh api repos/HenokHabtamu-72/PXF/actions/runs/<run-id>/artifacts`, download with `gh api repos/HenokHabtamu-72/PXF/actions/artifacts/<artifact-id>/zip > a.zip`. That download redirects to `*.blob.core.windows.net`; if your network blocks that host, either get it allowed, or add a step to the workflow that publishes the zipped bundle as a GitHub release asset (job permission `contents: write`, `gh release create build-<sha> ... --prerelease`) and download it from the release, which is served from `objects.githubusercontent.com` / `release-assets.githubusercontent.com`. MSVC must compile cleanly: no VLAs, no GCC-only extensions, no `M_PI` (use `juce::MathConstants`), qualify `juce::` names.

## 5. Code map

- `Source/PluginProcessor.*`: processor, state save/load, preview player mixing.
- `Source/PluginEditor.*`: main window: header (wordmark, Synth/Cosmos switch, tabs, preset display), page area, macro row, mod-source jack strip, keyboard with wheels. Tabs are `kNumTabs`/`kTabNames`. The editor destructor frees UI caches when the last editor closes (this fixed a crash on host unload); any new static image or font cache must be freed there too.
- `Source/engine/`: `Params.*` (registry; parameter IDs are permanent, append only), `SynthEngine.*` (voices, routing; `Spectral::fill` is already called for Chaos/Spectral oscillators), `Oscillator.*` (`Spectral::noteOn`/`render` already dispatched for `engChaos`/`engSpectral`), `Granular.*`, `Wavetables.*` (procedural table bank), `Filters.*`, `ModMatrix.h`, `Modulators.h`, `ModulationEngine.*`, `PhysicalEngine.*` (modal + body; a good model for a new engine), `SpectralEngine.*` (stubs: `SpectralOscBlock`, `SpectralOscState`, `SpectralGlobal`), and the per-module parameter files `PhysicalParams.*`, `SpectralParams.*` (stub `registerSpectralParams`, already called by the registry), `ModulationParams.*`. Engine enum: `engWavetable=0, engAnalog, engFm, engAdditive, engGranular, engModal, engChaos, engSpectral`.
- `Source/fx/`: the effect chain.
- `Source/presets/`: `Presets.*` (preset model, user folder), `FactoryPresets.cpp` (generated), `FactoryPresets{Physical,Modulation,Spectral}.cpp` (hand-written showcase presets; the Spectral one is empty and ready for chaos/spectral presets), `HeadlessSynth.*` (offline engine for renders and analysis), `PreviewPlayer.*`, `Favorites.*`.
- `Source/ui/`: `Widgets.*` (look and feel and every shared control), `Theme.*` (25 finishes, fonts, `sentenceCase`), `KnobRenderer.*`, `Pages.*` (synth pages; `OscPage` has empty control slots `d.chaos` and `d.spec` already laid out per engine, and `OscDisplay` draws the engine display), `ModalView.cpp`, `BodyView.*`, `Browser.*`, `Cosmos.*`.
- `Source/planets/`: planet catalogue and the CPU planet renderer.
- `tools/`: `RenderTool.cpp` (planets_render), the preset kit and the eight category modules.

## 6. Rules to keep

- Real-time safety: nothing on the audio thread may allocate, lock, log or touch files. Preallocate in `prepareToPlay`. Analysis, rendering, import and optimisation run on background threads and hand results over with atomics or lock-free FIFOs.
- CPU: compare `bench` before and after each engine change. Smooth parameters, avoid aliasing (oversample or band-limit nonlinear and chaotic oscillators), keep everything denormal-safe and NaN-guarded (a chaotic system must reset itself if it leaves its bounds).
- Parameters: append only, never rename or reorder IDs, choice lists or mod-source indices (saved songs and presets depend on them).
- UI design system (use `Source/ui/Widgets.h`; don't restyle the shared widgets): `drawPanel` (printed hairline outline with a sentence-case title), `drawWell` (recessed dark display) with `wellText`/`wellDim`/`wellGrid` for anything drawn inside it, `drawLed`, `ButtonStyle` (key, led, tab, segment, icon), `Knob`, `ChoiceBox`, `Switch`, `ModChip`, fonts `Fonts::ui/regular/mono/title`. Labels in sentence case, never all caps. Traces and graphs in `theme().accent2`; the accent colour only for small active marks. No glows, no gradient text. Check light finishes too (themes 3, 10, 18).
- Presets: one loudness target (the levelling loop), no clipping, no DC, real movement, macros 1 to 4 named by what they do, a mod-wheel route, an evocative name and a fitting planet.

## 7. Tasks, in order

1. **Ship what works now, so `main` gets a working plugin first.**
   a. Download the `Planets-VST3-Windows` artifact of the latest green run on the branch (run 50058685636, or a newer green one; see section 4) and commit the whole folder as `Builds/Windows/Planets.vst3/`, keeping its structure exactly (`Contents/x86_64-win/Planets.vst3`, `Contents/Resources/moduleinfo.json`).
   b. Write the new README (spec in task 7) with screenshots in `docs/images/`.
   c. Move `wip/spectral-chaos/ChaosSystems.h` and `wip/spectral-chaos/SpectralSource.h` into `Source/engine/` (self-contained headers, not included anywhere yet), then delete `wip/`.
   d. Commit, push the branch, wait for green CI, fast-forward `main` to the branch and push `main`. Confirm the workflow is green on `main`.
2. **Chaos engine (`engChaos`)**: pitch-tracked chaotic oscillators built on `ChaosSystems.h` (system time per sample = f0 / (cyclesPerUnit * sampleRate), sub-stepped below `maxStep`; normalise outputs with the calibrated mean/sd tables); an "order to chaos" control that moves from a stable tone through bifurcations into chaos; a detuned coupled twin, delayed feedback, drive, noise (deterministic vs stochastic), projection between the observables, external forcing from the warp-source audio; oversampled where needed, DC-blocked, level-normalised, can't blow up. Parameters: start from the draft (`git show 2ce6330:wip/spectral-chaos/SpectralParams.cpp`). Controls through the `d.chaos` slot in `OscPage`, a phase-portrait display in `OscDisplay`, remove the greying line. 8 to 10 showcase presets across categories.
3. **Spectral engine (`engSpectral`) and import**: partial-based resynthesis (about 64 partials, band-limited per note, recursive sine oscillators like the additive engine) from wavetable frames or imported audio analysed on a background thread; partial count, stretch/inharmonicity, shift, odd/even, tilt, rearrangement (spread, mirror, seeded shuffle, sort), transient/sustain balance, frequency-dependent decay and freeze, scan/time warp, and an A-to-B timbre morph by matched partials plus the smooth spectral-envelope latent in `SpectralSource.h` (not a crossfade), timbre independent of pitch (formant lock/shift). WAV import (Serum-style 2048-sample frames; honour a `clm ` chunk; any other audio becomes a table by pitch-synchronous slicing) into user table slots usable by the Wavetable and Spectral engines (append "User 1..8" to the table list); async file chooser and drag-and-drop onto the oscillator display; persist imported paths in the plugin state. UI through the `d.spec` slot and a partial-bar display; remove the greying line. 8 to 10 showcase presets.
4. **Lab tab** (add to `kNumTabs`/`kTabNames`; extend the render tool's `shot` views): **Evolve**: mutate the current sound by an amount and seed while keeping its identity (weight timbral parameters, keep pitch, level and structure), morph between two presets with an A/B slider, generate a family of variations, rank by similarity using `HeadlessSynth` renders and cheap perceptual features; results are normal presets the user can audition (hover) and save. **Match**: load an audio file, extract features (pitch, spectral envelope, centroid, amplitude envelope, noisiness, inharmonicity), optimise parameters on a background thread with `HeadlessSynth` renders (multi-resolution spectral plus envelope loss; random search plus coordinate descent or a small CMA-ES), show progress, return several editable candidates, cancellable. Logic in `Source/lab/`, page in `Source/ui/LabPage.*`.
5. **Polish**: screenshot every view on finishes 0, 3, 6, 10, 18 and fix anything inconsistent with section 6. Run pluginval on Linux. Check `bench` on the heaviest presets. Re-run the full preset analysis.
6. **Ship again**: push, wait for green Windows CI, replace `Builds/Windows/Planets.vst3/` with the new artifact, update the README for the new engines and the Lab, fast-forward `main` again, push, confirm green on `main`.
7. **README spec** (replace the old one entirely; keep `LICENSE`, AGPL-3.0): hero screenshot (Cosmos view); one-line tagline; the concept: each world is a sound; its moons are modulators that orbit with their own ellipse, tilt and period; gravity couples them; orbital resonance locks them into the ratios real moons keep (Io, Europa and Ganymede at 1:2:4); when a moon crosses the face of its world an eclipse fires a trigger; the resonant body remembers what you played. Then a compact engine list, filters and effects, the modulation system, presets and browser (229 presets in 8 categories, hover to hear, stars, your own presets), `docs/images/worlds.png`, a strip of finishes, and install steps: copy the whole `Builds/Windows/Planets.vst3` folder into `C:\Program Files\Common Files\VST3`, then in FL Studio use Options > Manage plugins > Find installed plugins and load Planets as a generator. Short text, tables and images. No build history, no tool names.

When you finish, report to the owner in plain words: what's in the build, the preset count per category, where the VST3 is, and anything you could not complete.
