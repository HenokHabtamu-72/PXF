cmake_minimum_required(VERSION 3.22)
project(PlanetsOrbitTests LANGUAGES CXX)

# Standalone so the catalogue can be checked without fetching JUCE or
# compiling the plug-in's graphics, resources and DSP.
enable_testing()
add_executable(test_moon_orbits TestMoonOrbits.cpp)
target_compile_features(test_moon_orbits PRIVATE cxx_std_17)
set_target_properties(test_moon_orbits PROPERTIES CXX_EXTENSIONS OFF)

# The test uses assert, including for inserting names into the catalogue set.
# Release builds must exercise the same checks as debug builds.
if(MSVC)
    target_compile_options(test_moon_orbits PRIVATE /UNDEBUG /utf-8)
else()
    target_compile_options(test_moon_orbits PRIVATE -UNDEBUG)
endif()

add_test(NAME moon_orbits COMMAND test_moon_orbits)
