#include "KnobRenderer.h"

namespace planets
{
KnobLook KnobLook::fromTheme (const Theme& t)
{
    KnobLook k;
    k.cap = t.cap;
    // Match the anodised face to the panel without tinting the engraved marker.
    k.capTop = t.light ? t.cap.brighter (0.11f)
                       : juce::Colour (0xff23262c).interpolatedWith (t.capTop, 0.10f);
    k.panel = t.panel;
    k.metal = t.capMetal;
    k.insert = ! t.capMetal;
    k.knurl = false;
    k.light = t.light;
    return k;
}

bool KnobLook::operator== (const KnobLook& o) const noexcept
{
    return cap == o.cap && capTop == o.capTop && panel == o.panel && metal == o.metal && insert == o.insert
        && knurl == o.knurl && light == o.light;
}

namespace
{
struct V3
{
    float x, y, z;
    V3 operator+ (V3 o) const noexcept { return { x + o.x, y + o.y, z + o.z }; }
    V3 operator* (float s) const noexcept { return { x * s, y * s, z * s }; }
    float dot (V3 o) const noexcept { return x * o.x + y * o.y + z * o.z; }
    V3 norm() const noexcept { const float l = std::sqrt (x * x + y * y + z * z); return l > 0 ? V3 { x / l, y / l, z / l } : V3 { 0, 0, 1 }; }
};

struct RGB { float r, g, b; };

RGB rgbOf (juce::Colour c) { return { c.getFloatRed(), c.getFloatGreen(), c.getFloatBlue() }; }

float smoothstep (float a, float b, float x)
{
    const float t = juce::jlimit (0.0f, 1.0f, (x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}

float hash1 (float n)
{
    const float s = std::sin (n * 12.9898f) * 43758.5453f;
    return s - std::floor (s);
}

const V3 kL = V3 { -0.50f, -0.80f, 0.95f }.norm();
const V3 kH = (kL + V3 { 0, 0, 1 }).norm();
const float kLightAz = std::atan2 (kL.y, kL.x);

/** Satin plastic. */
RGB satin (RGB base, V3 n, float shine)
{
    const float diff = std::max (0.0f, n.dot (kL));
    const float nh = std::max (0.0f, n.dot (kH));
    const float spec = (0.45f * std::pow (nh, 22.0f) + 0.40f * std::pow (nh, 110.0f)) * shine;
    const float env = 0.07f * juce::jlimit (0.0f, 1.0f, -n.y) * shine;
    const float k = 0.38f + 0.72f * diff;
    return { base.r * k + spec + env, base.g * k + spec + env, base.b * k + spec + env };
}

/** Spun (circularly brushed) metal: the highlight forms a bow tie pointing at the light. */
RGB spun (RGB base, V3 n, float theta, float rPx)
{
    const float a = std::pow (std::abs (std::cos (theta - kLightAz)), 7.0f);
    const float ring = 0.07f * (hash1 (std::floor (rPx * 1.6f)) - 0.5f);
    const float diff = std::max (0.0f, n.dot (kL));
    const float k = 0.50f + 0.22f * diff + 0.42f * a + ring;
    const float hi = 0.22f * std::pow (a, 5.0f);
    return { base.r * k + hi, base.g * k + hi, base.b * k + hi };
}

/** Polished metal edge: reflects a bright sky above and the dark panel below. */
RGB chrome (RGB base, V3 n)
{
    const float sky = 0.5f + 0.5f * juce::jlimit (-1.0f, 1.0f, -n.y * 1.3f);
    const float nh = std::max (0.0f, n.dot (kH));
    const float spec = 0.55f * std::pow (nh, 40.0f);
    const float k = 0.25f + 0.85f * sky;
    return { base.r * k + spec, base.g * k + spec, base.b * k + spec };
}

juce::Image renderBody (int d, const KnobLook& look)
{
    const int pad = KnobRenderer::pad (d);
    const int S = d + 2 * pad;
    juce::Image img (juce::Image::ARGB, S, S, true);
    juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);

    const float R = (float) d * 0.5f;
    const float c = (float) S * 0.5f;
    const int teeth = look.knurl ? juce::jlimit (18, 44, juce::roundToInt ((float) d * 0.62f)) : 0;
    const float depth = look.knurl ? 0.020f : 0.0f;
    const float bevel = look.knurl ? 0.17f : 0.11f;
    const float ins = KnobRenderer::insertRadius (look);
    const float groove = 0.025f;
    const RGB cap = rgbOf (look.cap), top = rgbOf (look.capTop);
    const float capLum = look.cap.getPerceivedBrightness();
    const float shine = capLum > 0.6f ? 0.45f : 1.0f;
    const float shadowA = look.light ? 0.30f : 0.58f;
    constexpr int SS = 3;

    for (int py = 0; py < S; ++py)
    {
        for (int px = 0; px < S; ++px)
        {
            float ar = 0, ag = 0, ab = 0, aa = 0;
            for (int sy = 0; sy < SS; ++sy)
                for (int sx = 0; sx < SS; ++sx)
                {
                    const float x = ((float) px + ((float) sx + 0.5f) / SS - c) / R;
                    const float y = ((float) py + ((float) sy + 0.5f) / SS - c) / R;
                    const float r = std::sqrt (x * x + y * y);
                    const float th = std::atan2 (y, x);

                    float edge = 1.0f, dEdge = 0.0f;
                    if (teeth > 0)
                    {
                        const float cs = std::cos ((float) teeth * th);
                        const float cp = std::max (0.0f, cs);
                        edge = 1.0f - depth * std::pow (cp, 6.0f);
                        dEdge = depth * 6.0f * (float) teeth * std::pow (cp, 5.0f) * std::sin ((float) teeth * th);
                    }

                    if (r > edge)
                    {
                        // contact shadow on the panel
                        const float ox = x - 0.03f, oy = y - 0.10f;
                        const float od = std::sqrt (ox * ox + oy * oy);
                        float a = (1.0f - smoothstep (0.84f, 1.24f, od)) * shadowA;
                        a = std::max (a, (1.0f - smoothstep (0.99f, 1.07f, r)) * 0.42f);
                        aa += a;
                        continue;
                    }

                    const V3 radial { r > 0 ? x / r : 0.0f, r > 0 ? y / r : 0.0f, 0.0f };
                    const V3 tangent { -radial.y, radial.x, 0.0f };
                    RGB col;

                    if (r > edge - bevel)
                    {
                        // rounded, knurled edge
                        const float t = juce::jlimit (0.0f, 1.0f, (r - (edge - bevel)) / bevel);
                        const float phi = std::pow (t, 1.5f) * juce::MathConstants<float>::pi * 0.45f;
                        float tilt = 0.0f;
                        if (teeth > 0)
                            tilt = 0.55f * std::sin ((float) teeth * th) * (0.35f + 0.65f * t) - 0.25f * dEdge / std::max (0.2f, edge);
                        const V3 n = (radial * std::sin (phi) + tangent * tilt + V3 { 0, 0, std::cos (phi) }).norm();
                        col = look.metal ? chrome (cap, n) : satin (cap, n, shine);
                        // the very rim falls away into shadow
                        const float rim = 1.0f - 0.35f * smoothstep (0.85f, 1.0f, t);
                        col = { col.r * rim, col.g * rim, col.b * rim };
                    }
                    else if (ins > 0.0f && r > ins && r < ins + groove)
                    {
                        // groove between the body and the metal insert
                        const float t = (r - ins) / groove;
                        const float ao = 0.35f + 0.4f * std::abs (t - 0.5f) * 2.0f;
                        col = { cap.r * ao, cap.g * ao, cap.b * ao };
                    }
                    else if (ins > 0.0f && r <= ins)
                    {
                        // Concave satin face, with a polished cut at the shoulder.
                        const float q = r / ins;
                        const float side = -0.42f * x - 0.91f * y;
                        const float face = 0.90f + 0.34f * side - 0.11f * q * q;
                        const float bevelLight = smoothstep (0.926f, 0.985f, q);
                        const float sheen = (0.09f + 0.12f * side) * bevelLight
                                          + 0.024f * smoothstep (0.46f, 0.86f, q);
                        col = { top.r * face + sheen, top.g * face + sheen, top.b * face + sheen };
                    }
                    else
                    {
                        // flat top with a whisper of a dome
                        const V3 n = (V3 { x * 0.10f, y * 0.10f, 1.0f }).norm();
                        col = look.metal ? spun (cap, n, th, r * R) : satin (cap, n, shine);
                    }

                    ar += juce::jlimit (0.0f, 1.0f, col.r);
                    ag += juce::jlimit (0.0f, 1.0f, col.g);
                    ab += juce::jlimit (0.0f, 1.0f, col.b);
                    aa += 1.0f;
                }

            constexpr float inv = 1.0f / (SS * SS);
            const float a = aa * inv;
            if (a <= 0.0f) continue;
            // colour channels were accumulated only for opaque samples (shadow samples are black)
            bd.setPixelColour (px, py, juce::Colour::fromFloatRGBA (ar / aa, ag / aa, ab / aa, a));
        }
    }
    return img;
}

struct CacheEntry { int d; KnobLook look; juce::Image img; };
std::vector<CacheEntry>& cache()
{
    static std::vector<CacheEntry> c;
    return c;
}
} // namespace

void KnobRenderer::releaseCache() { cache().clear(); }

juce::Image KnobRenderer::body (int diameterPx, const KnobLook& look)
{
    diameterPx = juce::jlimit (8, 400, diameterPx);
    auto& c = cache();
    for (auto& e : c)
        if (e.d == diameterPx && e.look == look)
            return e.img;
    if (c.size() > 48) c.erase (c.begin(), c.begin() + 16);
    c.push_back ({ diameterPx, look, renderBody (diameterPx, look) });
    return c.back().img;
}

juce::Point<float> KnobRenderer::draw (juce::Graphics& g, juce::Rectangle<float> r, float angle, const KnobLook& look,
                                       juce::Colour pointerColour, float opacity)
{
    const float scale = juce::jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const int dPx = juce::jlimit (8, 400, juce::roundToInt (r.getWidth() * scale));
    const auto img = body (dPx, look);
    const float S = (float) img.getWidth();
    const float x0 = std::round (r.getCentreX() * scale - S * 0.5f) / scale;
    const float y0 = std::round (r.getCentreY() * scale - S * 0.5f) / scale;
    g.setOpacity (opacity);
    g.drawImageTransformed (img, juce::AffineTransform::scale (1.0f / scale).translated (x0, y0));

    const juce::Point<float> c { x0 + S * 0.5f / scale, y0 + S * 0.5f / scale };
    const float R = (float) dPx * 0.5f / scale;
    const juce::Point<float> dir { std::sin (angle), -std::cos (angle) };
    const float ins = insertRadius (look);

    if (ins > 0.0f)
    {
        const float w = juce::jlimit (1.65f, 3.2f, R * 0.122f);
        juce::Path inlay;
        inlay.startNewSubPath (c + dir * (R * 0.46f));
        inlay.lineTo (c + dir * (R * 0.87f));
        const auto stroke = [] (float width)
        {
            return juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        };
        g.setColour (juce::Colours::black.withAlpha (opacity * 0.54f));
        g.strokePath (inlay, stroke (w + 1.25f));
        g.setColour (pointerColour.withMultipliedAlpha (opacity));
        g.strokePath (inlay, stroke (w));
    }
    else
    {
        // painted pointer, inside the knurled ring
        const float r0 = look.knurl ? 0.30f : 0.24f;
        const float r1 = look.knurl ? 0.76f : 0.84f;
        const float w = juce::jmax (1.4f, R * 0.09f);
        juce::Path p;
        p.startNewSubPath (c + dir * (R * r0));
        p.lineTo (c + dir * (R * r1));
        g.setColour (juce::Colours::black.withAlpha (0.30f * opacity));
        g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                      juce::AffineTransform::translation (0.0f, w * 0.35f));
        g.setColour (pointerColour.withMultipliedAlpha (opacity));
        g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    return c;
}

} // namespace planets
