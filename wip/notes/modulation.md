# Modulation notes

## Done
- LFO types Drift, Lorenz, Rossler, Brownian, Markov, Evolve (+ `lfoN_chaos`); gravity pair (Thomas attractor, `chaos_*`);
  motion recorder, 2 lanes (`motK_*`; stored in the preset as "motion" and in the plugin state); follower (`follow_*`);
  energy (`energy_*`); interval (`interval_range`); macros as matrix destinations (macro modulation); audio-rate filter FM (`filtN_fm_src/amt`).
- New mod sources (appended, indices are permanent): Motion 1, Motion 2, Chaos X, Chaos Y, Follower, Interval, Energy.
- 10 showcase presets in `Source/presets/FactoryPresetsModulation.cpp` (hooked into the factory list).

## Next
- Lab tab (`Source/ui/LabPage.*`): Motion, Generators (jacks for the new sources), Evolve, Match panels; `kNumTabs` 7; render tool `shot` views 9.
- `Source/lab/Evolution.*` (mutate / morph / family + similarity), `Source/lab/SoundMatch.*` (features, optimiser thread).
