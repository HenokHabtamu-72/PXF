# Planets

**A VST3 synthesizer with 33 worlds to play.** Choose a world for its sound and use its orbits to shape the rhythm.

[Install for Windows x64](#install-in-fl-studio)  ·  [Watch and listen · 13 seconds](https://raw.githubusercontent.com/HenokHabtamu-72/Planets/main/docs/Planets.mp4)  ·  [Explore the worlds](#cosmos)  ·  [Build from source](#build-from-source)

![Earth and the Moon in Planets with the Obsidian finish](docs/images/cosmos.png)

## Start with Saturn

Open **Cosmos**, select **Saturn** and play **Saturn Rings Pad**. Hold a low chord and turn **Ring Speed**. Bring up **Brightness** as you change chords. In **Synth → Global**, switch on **Body** and raise **Memory** to hear the previous chord ring through the next.

Open **Synth → Mod** to see how the patch moves. Four orbit modulators each have a period, tilt and eccentricity. Gravity couples them. The Laplace setting locks the first three periods to the 1:2:4 pattern of Io, Europa and Ganymede. When a modulator crosses the disc, its eclipse can trigger a filter sweep, a grain cloud or a ringing string.

![Saturn Rings Pad with the Strings wavetable open](docs/images/osc.png)

| In Synth | What you can play with |
| --- | --- |
| Four oscillators | Wavetable, analog, FM, additive, granular, modal, Chaos, Spectral and Sample on each oscillator, plus sub and noise |
| Resonance | 12 materials, eight exciters, coupled bodies and shared note memory |
| Tone | Three filters in series or parallel, audio-rate filter FM and 18 reorderable effects. Add copies of an effect or run two chains side by side |
| Motion | Eight LFOs, four envelopes, four orbits, two motion recorders, a modulation matrix and an arpeggiator |

Drag across the wavetable to scan its frames. Open **Mod sources** and drag a source onto a knob. Drop a WAV table with 2,048 samples per frame or a recording onto Wavetable or Spectral to fill one of eight shared slots. Keep the file in place for recall.

| Chaos | Spectral |
| --- | --- |
| ![Lorenz phase portrait](docs/images/chaos.png) | ![Strings morphing into choir](docs/images/spectral.png) |
| Move from a steady pitch to chaos across six systems. Couple a detuned twin or drive it with another oscillator. | Morph up to 64 partials between two timbres. Stretch, shuffle or freeze them while holding the formants in place. |

### Drag samples from FL Studio

Drag one audio file from the FL Studio Browser and release it over **Lab** to start **Match**. A clear single note works best. Hover to audition the four matches, then click one to load it. Drop several files together to fill the **Morph** slots.

To play the sample itself, select **Sample** or **Granular** in **Synth → Osc** and drop it onto the waveform. Dropping it on a Wavetable or Spectral display imports it into a user table instead. WAV, AIFF, FLAC, MP3 and OGG files are supported. **Sample** also plays SFZ instruments.

## Find a sound

Hover to audition **245 factory presets**. Filter by world, star favourites and save your own. Sort favourites by type or planet, then turn them into a pack. Every pack in `Documents/Planets/Packs` appears as its own bank.

| Arps | Basses | Synths | Keys | Plucks | Leads | FX | Textures |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 30 | 34 | 32 | 31 | 30 | 31 | 27 | 30 |

| Browse | Lab |
| --- | --- |
| ![Preset browser and world preview](docs/images/browser.png) | ![Three sounds to morph and a family of variations in Lab](docs/images/lab.png) |
| Pick a category or type part of a name. Hover to hear a patch, then click to load it. | Evolve variations, match a recorded note or morph up to four sounds. Click a slot to go back to its sound. |

## Cosmos

![All 33 worlds, from Mercury to Poltergeist](docs/images/worlds.png)

Drag a planet to turn it. Hover over a moon to see its name, orbital semi-major axis and period. **Orbit data → Linear distances** puts every orbit in the system on the same distance scale.

| Earth and the Moon | Saturn and its satellites |
| --- | --- |
| ![Earth and the Moon in full screen](docs/images/earth.png) | ![Titan and smaller moons around Saturn](docs/images/saturn.png) |

Double-click the sky to fill the plug-in window with the orbit. Use **←** and **→** to change worlds, **Space** to pause and **Esc** to return. **Menu → Reduce motion** pauses automatic rotation and disables transitions.

<details>
<summary>Moon counts, orbital scale and imagery</summary>

The December 2026 catalogue includes 462 moons across eight systems. Worlds with no known or confirmed satellites have none on screen.

| Earth | Mars | Jupiter | Saturn | Uranus | Neptune | Pluto | Eris |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 2 | 115 | 293 | 29 | 16 | 5 | 1 |

The view uses accelerated Keplerian motion. The overview compresses distances and enlarges small moons. Linear distances keeps tiny bodies visible as markers. Positions illustrate the orbits and do not predict the live sky. The four audio modulators run independently so switching worlds leaves their timing intact.

Satellite [discoveries](https://ssd.jpl.nasa.gov/sats/discovery.html), [mean elements](https://ssd.jpl.nasa.gov/sats/elem/) and [radii](https://ssd.jpl.nasa.gov/sats/phys_par/) come from JPL. The model uses a circular estimate for [S/2009 S 1](https://tamkin3.eps.harvard.edu/iauc/09000/09091.html) and the [Holler et al. orbit for Dysnomia](https://ntrs.nasa.gov/citations/20210012932).

Earth uses [Blue Marble, July 2004](https://science.nasa.gov/earth/earth-observatory/blue-marble-next-generation/base-topography/) by Reto Stöckli, NASA Earth Observatory, with simulated clouds. The Moon uses the [LROC color mosaic](https://svs.gsfc.nasa.gov/4720/) from NASA Goddard, Arizona State University and the Lunar Reconnaissance Orbiter team. Other surfaces are artistic interpretations.

</details>

Choose **Finish → Obsidian** for a near-black console, let the colours follow the world or pick any of 26 finishes.

![Six console finishes](docs/images/finishes.png)

## Install in FL Studio

1. [Download the repository](https://github.com/HenokHabtamu-72/Planets/archive/refs/heads/main.zip) and extract it.
2. Copy the complete [Builds/Windows/Planets.vst3](Builds/Windows/Planets.vst3) folder into `C:\Program Files\Common Files\VST3`.
3. In FL Studio, choose **Options → Manage plugins → Find installed plugins**. Load **Planets** as a generator.

## Build from source

For a Windows x64 build, use Git, CMake 3.22 or newer and Visual Studio with the C++ desktop tools. Run these commands in the repository root.

```powershell
cmake -B build -A x64 -DPLANETS_FORMATS=VST3
cmake --build build --config Release --target Planets_VST3 --parallel
```

CMake fetches JUCE 9.0.7 on the first configure. To use a local checkout, add `-DPLANETS_JUCE_PATH="C:/path/to/JUCE"` to the first command.

The plug-in bundle lands in `build/Planets_artefacts/Release/VST3/Planets.vst3`. See the [build workflow](.github/workflows/build.yml) for the Linux dependencies and the pluginval checks on both platforms.

[HenokHabtamu-72](https://github.com/HenokHabtamu-72) · [AGPL-3.0](LICENSE)
