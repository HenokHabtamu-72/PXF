// Standalone C++17 check for the embedded satellite catalogue and projection.
#include "../Source/planets/MoonOrbit.h"
#include <array>
#include <cassert>
#include <cstdio>
#include <set>
#include <string>

using namespace planets::astronomy;

double length (Vector v) { return std::sqrt (v.dot (v)); }

int main()
{
    std::array<int, 33> counts {}, expected { 0, 0, 1, 0, 2, 0, 115, 0, 0, 0, 0, 293, 0, 0, 29, 0, 16, 0, 5, 1 };
    std::set<std::string> names;
    for (auto& s : catalogue)
    {
        ++counts.at ((size_t) s.world);
        assert (names.insert (s.name).second);
        auto system = systemFor (s.world);
        assert (s.km * (1 - s.eccentricity) > system.radiusKm && s.days > 0);
        Projection view (system, 0.4, 0.24);
        Orbit orbit (s, view);
        assert (std::abs (length (orbit.point (0)) - (1 - s.eccentricity)) < 1e-10);
        assert (std::abs (length (orbit.point (tau/2)) - (1 + s.eccentricity)) < 1e-10);
        for (int i = 0; i < 128; ++i)
        {
            double t = i * s.days / 128;
            auto p = orbit.position (t);
            assert (length (p + orbit.position (t + s.days) * -1) < 1e-8);
            const double E = std::atan2 (p.dot (orbit.minor) / orbit.minor.dot (orbit.minor),
                                         p.dot (orbit.major) + s.eccentricity);
            const double M = s.anomaly * rad + tau * (t - s.epoch) / s.days;
            assert (std::abs (std::remainder (E - s.eccentricity * std::sin (E) - M, tau)) < 1e-8);
        }
        // One reflection for display coordinates (screen y grows down).
        double direction = orbit.position (0).cross (orbit.position (s.days/100)).dot (view (system.axis));
        if (std::string (s.name) == "Triton") assert (direction > 0);
        if (std::string (s.name) == "Io" || std::string (s.name) == "Moon") assert (direction < 0);
    }
    assert (counts == expected);
    std::printf ("%zu satellites passed\n", names.size());
}
