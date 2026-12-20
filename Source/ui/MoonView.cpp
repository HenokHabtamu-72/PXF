#include "MoonView.h"
#include <algorithm>

namespace planets
{
namespace
{
juce::Image makeDisc (const astronomy::Satellite& s, float radius)
{
    const int d = juce::jlimit (20, 280, juce::roundToInt (radius * 2.5f));
    for (int index : { 7, 8, 9, 10, 12, 13, 15, 17 })
        if (juce::String (s.name) == planetInfo (index).name)
            return PlanetRenderer::snapshot (index, d);

    juce::Image im (juce::Image::ARGB, d, d, true);
    juce::Graphics g (im);
    const float r = 0.5f * (float) d;
    const bool rock = s.world == 4 || s.radiusKm < 120;
    juce::Random random (juce::String (s.name).hashCode());
    juce::Path shape;
    if (rock)
    {
        for (int k = 0; k < 16; ++k)
        {
            const float a = (float) k * juce::MathConstants<float>::twoPi / 16.0f;
            const float scale = r * (0.82f + 0.18f * random.nextFloat());
            const float x = r + std::cos (a) * scale, y = r + std::sin (a) * scale * 0.77f;
            if (k == 0) shape.startNewSubPath (x, y);
            else shape.lineTo (x, y);
        }
        shape.closeSubPath();
    }
    else shape.addEllipse (0, 0, 2*r, 2*r);
    const auto ice = juce::Colour (s.world == 4 ? 0xffdfc5a8 : 0xffe1e0d9);
    juce::ColourGradient light (ice, r*0.35f, r*0.64f, juce::Colour (0xff101218), r*1.68f, r*0.92f, true);
    light.addColour (0.52, ice.darker (0.46f));
    light.addColour (0.87, juce::Colour (0xff333238));
    g.setGradientFill (light);
    g.fillPath (shape);
    g.reduceClipRegion (shape);
    for (int k = 0; k < 36; ++k)
    {
        const float x = random.nextFloat()*r*2, y = random.nextFloat()*r*2;
        const float size = k == 0 ? r*0.45f : r*random.nextFloat()*0.19f;
        g.setColour (juce::Colours::white.withAlpha (0.14f));
        g.fillEllipse (x, y + size*0.15f, size, size);
        g.setColour (juce::Colours::black.withAlpha (0.27f));
        g.fillEllipse (x, y, size, size);
    }
    return im;
}
}

void MoonView::Body::buildTrack()
{
    if (! front.isEmpty() || ! back.isEmpty()) return;
    auto last = orbit.point (0);
    for (int k = 1; k <= 192; ++k)
    {
        const auto p = orbit.point (astronomy::tau * (double) k / 192);
        auto& path = p.z > 0 ? front : back;
        if (k == 1 || (last.z > 0) != (p.z > 0))
            path.startNewSubPath ((float) last.x * axis, (float) last.y * axis);
        path.lineTo ((float) p.x * axis, (float) p.y * axis);
        last = p;
    }
}

float MoonView::prepare (int world, juce::Rectangle<int> area, float radius, bool useLinear)
{
    planet = world;
    linear = useLinear;
    centre = area.getCentre().toFloat();
    bodies.clear();
    order.clear();
    hovered = nullptr;
    const auto& info = planetInfo (world);
    const auto system = astronomy::systemFor (world);
    const auto tilt = std::remainder ((double) info.tiltDeg, 180.0);
    const astronomy::Projection camera (system, tilt * astronomy::rad, (info.ringOuter > 0 ? 21 : 14) * astronomy::rad);
    double farthest = 0;
    for (const auto& s : astronomy::catalogue)
    {
        if (s.world != world) continue;
        bodies.emplace_back (astronomy::Orbit (s, camera));
        farthest = std::max (farthest, s.km * (1 + s.eccentricity));
    }
    if (bodies.empty()) return radius;

    // The overview compresses separation between whole ellipses, never the eccentric
    // anomaly or the distance along one ellipse. Linear mode shares a single km/pixel.
    const double halfWidth = 0.465 * area.getWidth(), halfHeight = 0.44 * area.getHeight();
    const double pxPerKm = std::min (halfWidth, halfHeight) / farthest;
    const double outer = std::min (halfWidth, halfHeight / (0.35 + 0.77 * std::abs (std::sin (tilt * astronomy::rad))));
    const double ring = std::max (1.0, (double) info.ringOuter);
    globeRadius = linear ? (float) (system.radiusKm * pxPerKm)
                         : std::min (radius, (float) (outer / (ring + (ring > 1 ? 1.2 : 1.0))));
    const double r = globeRadius;
    for (auto& b : bodies)
    {
        order.push_back (&b);
        const auto& s = b.orbit.data;
        const double rel = s.km / system.radiusKm;
        const double edge = ring * r;
        double f = std::log (std::max (1.0, rel / ring)) / std::log (farthest / (system.radiusKm * ring));
        if (bodies.size() == 1) f = 0.82;
        else if (world == 4) f = (s.km < 10000 ? 0.34 : 0.88);
        else if (world == 6) f = std::pow (f, 0.64);
        else if (world == 11 || world == 14) f = std::pow (f, 0.61);
        const double axis = rel < ring ? rel * r : edge + (outer - edge) * (0.075 + 0.925*f);
        b.axis = (float) (linear ? s.km * pxPerKm : axis);
        b.primary = bodies.size() <= 5 || s.radiusKm > 500 || juce::String (s.name) == "Enceladus";
        double size = s.radiusKm * pxPerKm;
        if (! linear)
        {
            if (world == 2) size = r * s.radiusKm / system.radiusKm;
            else if (world == 4) size = r * (s.km < 10000 ? 0.081 : 0.055);
            else if (world == 19) size = r * 0.18;
            else if (world == 18) size = r * (s.radiusKm > 500 ? 0.21 : 0.033);
            else if (s.radiusKm > 100) size = r * 0.12 * std::sqrt (s.radiusKm / 2631.2);
        }
        b.size = (float) std::max (s.radiusKm > 100 || bodies.size() <= 5 ? 2.0 : 1.05, size);
        if (world == 2 && ! linear)
            lunarDisc.setup (3, juce::jlimit (20, 320, juce::roundToInt (b.size * 2)));
        else if (b.size > 2.5f) b.image = makeDisc (s, b.size);
        if (b.primary) b.buildTrack();
    }
    return juce::jmax (globeRadius, 2.0f);
}

void MoonView::update (double seconds, juce::Point<float> cursor)
{
    const auto days = 4.0 + seconds * astronomy::systemFor (planet).daysPerSecond;
    hovered = nullptr;
    float best = 9;
    for (auto& b : bodies)
    {
        const auto point = b.orbit.position (days);
        // Keep the near side of the Moon facing Earth as it travels around the disc.
        if (planet == 2) lunarTurns = std::atan2 (-point.x, -point.z) / astronomy::tau;
        b.pos = centre + juce::Point<float> ((float) point.x, (float) point.y) * b.axis;
        b.depth = point.z * b.axis;
        if (b.depth < 0 && b.pos.getDistanceFrom (centre) + b.size < globeRadius) continue;
        const float distance = b.pos.getDistanceFrom (cursor) - b.size;
        if (distance < best) { best = distance; hovered = &b; b.buildTrack(); }
    }
    std::sort (order.begin(), order.end(), [] (auto* a, auto* b) { return a->depth < b->depth; });
}

void MoonView::draw (juce::Graphics& g, bool foreground, bool showTracks)
{
    if (bodies.empty()) return;
    juce::Graphics::ScopedSaveState state (g);
    const auto colour = juce::Colour (0xffcee3ff);
    const auto shift = juce::AffineTransform::translation (centre.x, centre.y);
    for (const auto& b : bodies)
    {
        const bool selected = &b == hovered;
        if (! selected && (! b.primary || ! showTracks)) continue;
        juce::Graphics::ScopedSaveState pathState (g);
        if (foreground && b.depth < 0 && b.size > 2.5f)
        {
            // The near arc can overlap the far side of its own moon at elongation.
            juce::Path mask;
            mask.setUsingNonZeroWinding (false);
            mask.addRectangle (g.getClipBounds().toFloat());
            mask.addEllipse (juce::Rectangle<float> (2*b.size, 2*b.size).withCentre (b.pos));
            g.reduceClipRegion (mask);
        }
        const float alpha = bodies.size() <= 2 ? 0.34f : 0.20f;
        g.setColour (colour.withAlpha (selected ? 0.83f : (foreground ? alpha : alpha * 0.61f)));
        g.strokePath (foreground ? b.front : b.back, juce::PathStrokeType (selected ? 1.3f : 0.9f), shift);
    }
    for (auto* b : order)
    {
        if ((b->depth >= 0) != foreground) continue;
        const float r = b->size;
        const auto box = juce::Rectangle<float> (2*r, 2*r).withCentre (b->pos);
        if (planet == 2 && ! linear)
        {
            juce::Graphics::ScopedSaveState lunarState (g);
            const float scale = r * 2 / (float) lunarDisc.diameter();
            g.addTransform (juce::AffineTransform::scale (scale, scale, b->pos.x, b->pos.y));
            lunarDisc.draw (g, b->pos, 0, 0, lunarTurns);
        }
        else if (b->image.isValid())
        {
            g.setOpacity (1.0f);
            const float pad = (float) b->image.getWidth() / (float) juce::jlimit (20, 280, juce::roundToInt (r*2.5f));
            g.drawImage (b->image, box.expanded (r*(pad - 1)));
        }
        else
        {
            g.setColour (colour.withAlpha (b->primary || b == hovered ? 0.98f : (foreground ? 0.60f : 0.39f)));
            g.fillEllipse (box);
        }
        if (b == hovered)
        {
            g.setColour (colour.withAlpha (0.82f));
            g.drawEllipse (box.expanded (5), 1);
        }
    }
}

juce::String MoonView::countLabel() const
{
    if (empty()) return planet >= 21 ? "No confirmed moons" : "No known moons";
    return juce::String ((int) bodies.size()) + (bodies.size() == 1 ? " moon" : " moons");
}

juce::String MoonView::readout() const
{
    if (empty()) return countLabel();
    const auto& s = (hovered != nullptr ? *hovered :
        *std::max_element (bodies.begin(), bodies.end(), [] (const Body& a, const Body& b)
            { return a.orbit.data.radiusKm < b.orbit.data.radiusKm; })).orbit.data;
    const auto period = s.days < 1 ? juce::String (s.days * 24, 2) + " h" : juce::String (s.days, 2) + " d";
    return juce::String (s.name) + "    " + juce::String ((int) s.km) + " km    " + period;
}
} // namespace planets
