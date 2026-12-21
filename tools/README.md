# Planets developer tools

## Check the moon catalogue

The [orbit test](TestMoonOrbits.cpp) exercises the same [satellite catalogue](../Source/planets/Satellites.h) and [projection code](../Source/planets/MoonOrbit.h) as the plug-in. It runs with CMake 3.22 or newer and a C++17 compiler. No JUCE checkout, audio device or plug-in host is required.

Run these commands from the repository root.

```sh
cmake -S tools -B build-orbits -DCMAKE_BUILD_TYPE=Release
cmake --build build-orbits --config Release
ctest --test-dir build-orbits -C Release --output-on-failure
```

Use `-V` with CTest to see the satellite count. The test checks the count for each world, unique names, orbit dimensions, direction and periodicity. It also samples 128 points per orbit to check the solution to Kepler’s equation.

The test target keeps assertions enabled in Release mode. If you update the catalogue, check the expected counts in the test against the sources before changing them.

## Render presets and screenshots

The [render tool](RenderTool.cpp) uses the full instrument. Configure the [top-level project](../README.md#build-from-source) with `-DPLANETS_BUILD_TOOLS=ON` and build the `planets_render` target. Keep that build in a separate directory from `build-orbits`.
