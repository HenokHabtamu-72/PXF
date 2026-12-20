#pragma once

#include "Satellites.h"
#include <cmath>

namespace planets::astronomy
{
constexpr double tau = 6.283185307179586;
constexpr double rad = tau / 360.0;

struct Vector
{
    double x, y, z;
    Vector operator+ (Vector v) const { return { x + v.x, y + v.y, z + v.z }; }
    Vector operator* (double k) const { return { x * k, y * k, z * k }; }
    double dot (Vector v) const { return x * v.x + y * v.y + z * v.z; }
    Vector cross (Vector v) const { return { y*v.z - z*v.y, z*v.x - x*v.z, x*v.y - y*v.x }; }
    Vector unit() const { return *this * (1.0 / std::sqrt (dot (*this))); }
};

inline Vector pole (double ra, double dec)
{
    return { std::cos (ra*rad) * std::cos (dec*rad), std::sin (ra*rad) * std::cos (dec*rad), std::sin (dec*rad) };
}

struct System
{
    Vector axis;
    double radiusKm, daysPerSecond;
};

// Positive rotation pole in ICRF, equatorial radius, and a common time scale per system.
// Uranus and Pluto have southward spin poles. Eris is aligned with Dysnomia's orbit.
inline System systemFor (int world)
{
    switch (world)
    {
        case 2:  return { { 0, 0, 1 }, 6378.1, 0.65 };
        case 4:  return { pole (317.68, 52.89), 3396.2, 0.026 };
        case 6:  return { pole (268.06, 64.50), 71492, 0.095 };
        case 11: return { pole (40.59, 83.54), 60268, 0.085 };
        case 14: return { pole (77.311, 15.175), 25559, 0.085 };
        case 16: return { pole (299.36, 43.46), 24764, 0.12 };
        case 18: return { pole (132.993, -6.163), 1188.3, 0.23 };
        case 19: return { pole (36.17, 44.51), 1163, 0.42 };
        default: return { { 0, 0, 1 }, 1, 0 };
    }
}

// Rotate the ICRF orbital plane into the same orthographic view as PlanetRenderer.
// The camera looks down +screen depth toward the origin. Positive z is nearer.
struct Projection
{
    Vector right, up, nearAxis;

    Projection (const System& system, double tilt, double elevation)
    {
        const auto y = system.axis;
        // View from the line of equinoxes, with the ecliptic pole toward screen up.
        const auto x = y.cross (pole (270, 66.56071).cross (y)).unit();
        const auto z = x.cross (y);
        const auto vertical = y * std::cos (elevation) + z * -std::sin (elevation);
        right = x * std::cos (tilt) + vertical * -std::sin (tilt);
        up = x * std::sin (tilt) + vertical * std::cos (tilt);
        nearAxis = y * std::sin (elevation) + z * std::cos (elevation);
    }

    Vector operator() (Vector v) const { return { right.dot (v), -up.dot (v), nearAxis.dot (v) }; }
};

struct Orbit
{
    Vector major, minor;
    const Satellite& data;

    Orbit (const Satellite& s, const Projection& view) : data (s)
    {
        // Each row carries its own reference pole (Laplace, equator or ecliptic).
        const auto p = pole (s.poleRA, s.poleDec);
        const Vector x { -std::sin (s.poleRA*rad), std::cos (s.poleRA*rad), 0 };
        const auto y = p.cross (x);
        const double n = s.node*rad, i = s.inclination*rad, w = s.periapsis*rad;
        const auto u = x * std::cos (n) + y * std::sin (n);
        const auto v = p.cross (u) * std::cos (i) + p * std::sin (i);
        major = view (u * std::cos (w) + v * std::sin (w));
        minor = view (u * -std::sin (w) + v * std::cos (w)) * std::sqrt (1 - s.eccentricity*s.eccentricity);
    }

    // In units of semi-major axis, with the parent at the focus.
    Vector point (double E) const
    {
        return major * (std::cos (E) - data.eccentricity) + minor * std::sin (E);
    }

    Vector position (double days) const
    {
        const double M = std::remainder (data.anomaly * rad + tau * ((days - data.epoch) / data.days), tau);
        double E = M;
        for (int k = 0; k < 10; ++k)
        {
            const double step = (E - data.eccentricity * std::sin (E) - M) / (1 - data.eccentricity * std::cos (E));
            E -= step;
            if (std::abs (step) < 1.0e-11) break;
        }
        return point (E);
    }
};
} // namespace planets::astronomy
