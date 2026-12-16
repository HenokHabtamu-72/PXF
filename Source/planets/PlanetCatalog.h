#pragma once

#include <cstdint>

namespace planets
{
struct PlanetInfo
{
    const char* id;          // resource prefix, e.g. "mars" -> mars_albedo.jpg / mars_height.png
    const char* name;
    const char* kind;
    const char* system;
    const char* sound;       // the world's sonic character
    const char* fact;
    uint32_t atmosphere;     // ARGB rim glow colour, alpha = strength
    float tiltDeg;           // axial tilt as seen in the viewer
    float spin;              // relative rotation speed
    float cloudSpin;         // relative cloud-layer speed (only if clouds exist)
    bool hasClouds;
    float ringInner, ringOuter;   // in planet radii, 0 = none
    uint32_t ringColour;
    float emission;          // night-side glow for lava / hot worlds
    float sea;               // specular ocean strength
    bool twoSuns;
};

constexpr int kNumPlanets = 33;

inline const PlanetInfo& planetInfo (int i)
{
    static const PlanetInfo p[kNumPlanets] = {
        { "mercury", "Mercury", "Scorched rocky planet", "Sol",
          "Fast, bright, metallic. Quick plucks, FM sparks and hot arps.",
          "A year on Mercury lasts only 88 days.",
          0x00000000u, 2.0f, 1.0f, 0.0f, false, 0, 0, 0, 0.0f, 0.0f, false },
        { "venus", "Venus", "Greenhouse world", "Sol",
          "Thick, saturated, acidic. Dense pads and heavy drive.",
          "Hot enough under its clouds to melt lead.",
          0x99F2C46Bu, 177.0f, 0.35f, 0.6f, false, 0, 0, 0, 0.0f, 0.0f, false },
        { "earth", "Earth", "Ocean world", "Sol",
          "Organic and warm. Keys, strings and analog pads.",
          "The only world known to carry life.",
          0x995CB8FFu, 23.4f, 1.0f, 1.25f, true, 0, 0, 0, 0.0f, 0.8f, false },
        { "luna", "Luna", "Moon of Earth", "Sol",
          "Dusty and nostalgic. Lo-fi keys and silver bells.",
          "Always shows Earth the same face.",
          0x00000000u, 6.7f, 0.5f, 0.0f, false, 0, 0, 0, 0.0f, 0.0f, false },
        { "mars", "Mars", "Desert planet", "Sol",
          "Gritty and dry. Growls, dusty basses and storms.",
          "Olympus Mons rises 22 km above the plains.",
          0x66E8936Au, 25.2f, 0.9f, 0.0f, false, 0, 0, 0, 0.0f, 0.0f, false },
        { "ceres", "Ceres", "Dwarf planet", "Asteroid belt",
          "Small and percussive. Mallets, clicks and tight plucks.",
          "The largest body in the asteroid belt.",
          0x00000000u, 4.0f, 1.3f, 0.0f, false, 0, 0, 0, 0.0f, 0.0f, false },
        { "jupiter", "Jupiter", "Gas giant", "Sol",
          "Massive and stormy. Walls of saws and huge drones.",
          "Its Great Red Spot is wider than Earth.",
          0x55F5D3A8u, 3.1f, 1.6f, 0.0f, false, 0, 0, 0, 0.0f, 0.0f, false },
        { "io", "Io", "Volcanic moon", "Jupiter",
          "Aggressive and molten. Distorted basses and screamers.",
          "The most volcanically active body known.",
          0x33FFD25Au, 2.0f, 0.8f, 0.0f, false, 0, 0, 0, 0.25f, 0.0f, false },
        { "europa", "Europa", "Ice-shell moon", "Jupiter",
          "Cold and glassy. Icy bells over a deep ocean drone.",
          "A salty ocean hides beneath its ice.",
          0x33BFE6FFu, 0.5f, 0.6f, 0.0f, false, 0, 0, 0, 0.0f, 0.35f, false },
        { "ganymede", "Ganymede", "Giant moon", "Jupiter",
          "Electric and magnetic. Buzzing auroras and wide leads.",
          "The only moon with its own magnetic field.",
          0x3388FFD0u, 0.3f, 0.7f, 0.0f, false, 0, 0, 0, 0.0f, 0.0f, false },
        { "callisto", "Callisto", "Ancient moon", "Jupiter",
          "Dark and ancient. Ritual drones and slow pulses.",
          "The most heavily cratered surface in the Solar System.",
          0x00000000u, 0.0f, 0.5f, 0.0f, false, 0, 0, 0, 0.0f, 0.0f, false },
        { "saturn", "Saturn", "Ringed gas giant", "Sol",
          "Resonant and golden. Ringing textures and tuned resonators.",
          "Its rings are made mostly of water ice.",
          0x55F7E2B0u, 26.7f, 1.4f, 0.0f, false, 1.25f, 2.3f, 0xFFE8D6AEu, 0.0f, 0.0f, false },
        { "titan", "Titan", "Hazy moon", "Saturn",
          "Murky and hazy. Lo-fi pads and methane rain.",
          "Has lakes and seas of liquid methane.",
          0xCCF0A040u, 0.3f, 0.4f, 0.5f, true, 0, 0, 0, 0.0f, 0.2f, false },
        { "enceladus", "Enceladus", "Geyser moon", "Saturn",
          "Sparkling sprays. Granular bursts and shimmer.",
          "Fires geysers of water ice into space.",
          0x66DDF6FFu, 0.0f, 0.9f, 0.0f, false, 0, 0, 0, 0.0f, 0.0f, false },
        { "uranus", "Uranus", "Sideways ice giant", "Sol",
          "Cold and tilted. Glassy digital leads, sideways motion.",
          "Spins on its side, tilted 98 degrees.",
          0x8899F0F0u, 82.0f, 0.9f, 0.0f, false, 1.6f, 2.0f, 0x55A8C8D8u, 0.0f, 0.0f, false },
        { "miranda", "Miranda", "Patchwork moon", "Uranus",
          "Fractured and strange. Glitched, stitched-together timbres.",
          "Its cliffs drop 20 km straight down.",
          0x00000000u, 8.0f, 0.8f, 0.0f, false, 0, 0, 0, 0.0f, 0.0f, false },
        { "neptune", "Neptune", "Windy ice giant", "Sol",
          "Deep and windy. Oceanic bass and supersonic wind.",
          "Its winds reach 2,100 km/h.",
          0x996B8CFFu, 28.3f, 1.1f, 1.6f, true, 0, 0, 0, 0.0f, 0.0f, false },
        { "triton", "Triton", "Retrograde moon", "Neptune",
          "Backwards and frozen. Reversed grains and retrograde arps.",
          "Orbits Neptune backwards.",
          0x33FFE0E8u, 0.0f, -0.7f, 0.0f, false, 0, 0, 0, 0.0f, 0.0f, false },
        { "pluto", "Pluto", "Dwarf planet", "Kuiper belt",
          "Lonely and distant, with a warm heart. Soft leads and keys.",
          "Its heart-shaped glacier is nitrogen ice.",
          0x33C8D8FFu, 57.0f, 0.5f, 0.0f, false, 0, 0, 0, 0.0f, 0.0f, false },
        { "eris", "Eris", "Distant dwarf planet", "Scattered disc",
          "Bright and frozen. Crystalline stillness.",
          "Takes 559 years to circle the Sun.",
          0x22E8F0FFu, 44.0f, 0.4f, 0.0f, false, 0, 0, 0, 0.0f, 0.0f, false },
        { "sedna", "Sedna", "Detached object", "Inner Oort cloud",
          "Deep red, deep space. Dark cinematic drones.",
          "One of the reddest objects in the Solar System.",
          0x00000000u, 12.0f, 0.3f, 0.0f, false, 0, 0, 0, 0.0f, 0.0f, false },
        { "kepler22b", "Kepler-22b", "Ocean exoplanet", "Kepler-22",
          "Lush and flowing. Endless warm pads.",
          "Orbits inside its star's habitable zone.",
          0x9966C8FFu, 18.0f, 0.8f, 1.3f, true, 0, 0, 0, 0.0f, 0.9f, false },
        { "kepler452b", "Kepler-452b", "Earth's cousin", "Kepler-452",
          "Nostalgic and golden. Faded keys and tape warmth.",
          "Older and larger than Earth, around a Sun-like star.",
          0x88FFD8A0u, 20.0f, 0.9f, 1.2f, true, 0, 0, 0, 0.0f, 0.6f, false },
        { "proximab", "Proxima b", "Eyeball planet", "Proxima Centauri",
          "Flaring and unstable. Stutters, flares and red light.",
          "The nearest known exoplanet to the Sun.",
          0x66FF8A6Au, 5.0f, 0.25f, 0.0f, false, 0, 0, 0, 0.0f, 0.5f, false },
        { "trappist1e", "TRAPPIST-1e", "Resonant-chain world", "TRAPPIST-1",
          "Locked in resonance. Polyrhythmic arps and sequences.",
          "One of seven planets locked in orbital resonance.",
          0x66FFB08Au, 10.0f, 0.6f, 0.8f, true, 0, 0, 0, 0.0f, 0.6f, false },
        { "kepler16b", "Kepler-16b", "Circumbinary giant", "Kepler-16",
          "Twin-sun duality. Beating, stereo-split tones.",
          "Orbits two suns at once.",
          0x55E8D8C0u, 14.0f, 1.0f, 0.0f, false, 0, 0, 0, 0.0f, 0.0f, true },
        { "cancri55e", "55 Cancri e", "Lava world", "55 Cancri",
          "Diamond and lava. Crystalline bells and molten bass.",
          "Its interior may be rich in diamond.",
          0x88FF7A30u, 6.0f, 0.5f, 0.0f, false, 0, 0, 0, 1.0f, 0.0f, false },
        { "hd189733b", "HD 189733 b", "Blue hot Jupiter", "HD 189733",
          "Glass rain. Sharp, shimmering textures in fast motion.",
          "It rains glass there, sideways.",
          0x995AA0FFu, 8.0f, 2.0f, 0.0f, false, 0, 0, 0, 0.0f, 0.0f, false },
        { "wasp12b", "WASP-12b", "Dying hot Jupiter", "WASP-12",
          "Torn and stretched. Ripping basses and warped tones.",
          "Slowly being devoured by its star.",
          0xAAFF6A2Au, 10.0f, 1.8f, 0.0f, false, 0, 0, 0, 0.6f, 0.0f, false },
        { "tres2b", "TrES-2b", "Darkest known planet", "TrES-2",
          "Pitch black. Heavy sub and dark-matter basses.",
          "Reflects less than 1% of the light that hits it.",
          0x66C0203Cu, 6.0f, 0.9f, 0.0f, false, 0, 0, 0, 0.35f, 0.0f, false },
        { "j1407b", "J1407b", "Super-ringed planet", "J1407",
          "Colossal rings. Massive resonances and swells.",
          "Its rings are some 200 times wider than Saturn's.",
          0x44FFD0A0u, 32.0f, 0.7f, 0.0f, false, 1.3f, 3.4f, 0xFFD9A066u, 0.0f, 0.0f, false },
        { "gj1214b", "GJ 1214 b", "Steam world", "GJ 1214",
          "Hot fog. Breathy, steaming pads.",
          "A world wrapped in steam and haze.",
          0xBBE8EEF0u, 12.0f, 0.5f, 0.7f, true, 0, 0, 0, 0.0f, 0.0f, false },
        { "poltergeist", "Poltergeist", "Pulsar planet", "PSR B1257+12",
          "Pulsing and irradiated. Ticking, rhythmic and eerie.",
          "Orbits a dead star spinning 160 times a second.",
          0x88B070FFu, 15.0f, 0.8f, 0.0f, false, 0, 0, 0, 0.15f, 0.0f, false },
    };
    return p[(i < 0 || i >= kNumPlanets) ? 0 : i];
}

} // namespace planets
