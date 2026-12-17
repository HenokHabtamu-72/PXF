# Spectral and chaos engine notes

## Plan
- Params: `SpectralParams.*` (per oscillator: `ch_*` chaos, 9; `sp_*` spectral, 18). Draft in this folder (`SpectralParams.patch`).
- Engine: `SpectralEngine.*` (chaos + spectral render), analysis in `SpectralAnalysis.*`, import in `TableImport.*`.
- `ChaosSystems.h` here: Lorenz, Rossler, Chua, driven Duffing, pendulum, logistic map, RK4 step, calibrated pitch/level tables.
- User tables: `WavetableBank::tableNames()` + "User 1..8" (appended); `SynthEngine` routes user indices through the spectral module.
- UI: `OscPage` chaos/spectral rows (`d.chaos`, `d.spec` slots), `OscDisplay` phase portrait + partial bars, Import button, drag and drop.
- Persistence: plugin state keeps imported table paths (`utable0..7`).
- Presets: `FactoryPresetsSpectral.cpp` (about 10).

## Status
Nothing merged yet beyond the reserved engine indices and hooks.
