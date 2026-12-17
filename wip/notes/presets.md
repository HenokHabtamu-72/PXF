# Preset notes

## Done
- Render tool: transport for renders, Arps render a held chord, FX a single note, `#N` exact index filter, tail column and RUNAWAY flag.
- Analog pulse DC fix (difference of zero-mean saws is DC-free); effect-chain input DC blocker (1:1 FM makes a 0 Hz sideband).
- Kit, generator and XML analysis in `tools/`; 30 basses, 27 leads.
- Loudness: "loud" = K-weighted BS.1770 short-term (90th percentile of 400 ms windows); tail on the same scale;
  one common target `TARGET_LOUD = -13`, `PEAK_CEIL = -1`; master clamp +6 dB.
- `check()` requires macros 1 to 4 named and a mod-wheel route.

## Workflow per category module
    export PLANETS_PARAMS=/path/to/params.txt      # planets_render params > params.txt
    python3 tools/gen_presets.py --xml OUTDIR <Category>
    python3 tools/gen_presets.py --analyze-xml OUTDIR OUT.txt
    python3 tools/gen_presets.py --level OUT.txt    # writes trims + FactoryPresets.cpp
    python3 tools/gen_presets.py --stats

## Wavetable loudness map (osc level .8, positions 0/.25/.5/.75/1, dB)
- Saw Stack -15..-19 (about 12 dB quieter than the others: constant phase offset + per-frame peak normalisation)
- Pulse Width -1..-14 at pos 1; Harmonic Series/Sweep -4..-15; Metallic -7..-14; Resonant Sweep -6..-13
- Brass pos 1 -17; Reed -1..-19; Formant Saw -5..-21; most others -1..-8

## Next
- Modules synths, keys, plucks, arps, textures, fx (about 25 each).
- Trim "Ganymede Field" (Basses): peak -0.2 dBFS, flagged HOT.
