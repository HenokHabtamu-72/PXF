#include "PlanetRenderer.h"
#include <BinaryData.h>
#include <cmath>
#include <deque>
#include <map>

namespace planets
{
namespace
{
constexpr float kPi = 3.14159265358979f;

juce::Image loadResource (const juce::String& name)
{
    int size = 0;
    if (auto* data = BinaryData::getNamedResource (name.toRawUTF8(), size))
        return juce::ImageFileFormat::loadFrom (data, (size_t) size);
    return {};
}

void toGrey (const juce::Image& img, int& w, int& h, std::vector<uint8_t>& out)
{
    w = img.getWidth();
    h = img.getHeight();
    out.resize ((size_t) (w * h));
    const juce::Image::BitmapData bd (img, juce::Image::BitmapData::readOnly);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            const auto c = bd.getPixelColour (x, y);
            out[(size_t) (y * w + x)] = (uint8_t) ((c.getRed() + c.getGreen() + c.getBlue()) / 3);
        }
}

inline float clamp01f (float x) noexcept { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }

inline float smooth (float a, float b, float x) noexcept
{
    const float t = clamp01f ((x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}

/** Ring optical depth 0..1 at radius r (planet radii). */
float ringDensity (int type, float r, float inner, float outer) noexcept
{
    if (r < inner || r > outer) return 0.0f;
    const float edge = smooth (inner, inner + 0.03f, r) * (1.0f - smooth (outer - 0.03f, outer, r));
    float d = 0.0f;
    if (type == 1)
    {
        if (r < 1.52f)      d = 0.16f + 0.05f * std::sin (r * 90.0f);
        else if (r < 1.95f) d = 0.72f + 0.16f * std::sin (r * 140.0f) * std::sin (r * 37.0f) + 0.08f * std::sin (r * 410.0f);
        else if (r < 2.02f) d = 0.05f;
        else                d = 0.52f + 0.08f * std::sin (r * 220.0f);
        if (r > 2.205f && r < 2.222f) d = 0.06f;
    }
    else if (type == 2)
    {
        static const float rr[] = { 1.64f, 1.66f, 1.68f, 1.72f, 1.75f, 1.78f, 1.84f, 1.90f, 1.975f };
        static const float ww[] = { .004f, .004f, .004f, .005f, .004f, .005f, .006f, .006f, .012f };
        for (int i = 0; i < 9; ++i)
            d += std::exp (-((r - rr[i]) / ww[i]) * ((r - rr[i]) / ww[i])) * (i == 8 ? 0.95f : 0.55f);
        return juce::jlimit (0.0f, 1.0f, d);
    }
    else
    {
        d = 0.5f + 0.28f * std::sin (r * 23.0f + 1.3f) * std::sin (r * 7.1f) + 0.1f * std::sin (r * 97.0f);
        static const float gaps[] = { 1.9f, 2.4f, 2.65f, 3.0f };
        for (float gp : gaps)
            d *= 1.0f - 0.92f * std::exp (-((r - gp) / 0.025f) * ((r - gp) / 0.025f));
    }
    return juce::jlimit (0.0f, 1.0f, d * edge);
}

inline uint32_t packPremul (float r, float g, float b, float a) noexcept
{
    a = clamp01f (a);
    const auto ch = [a] (float v) { return (uint32_t) (juce::jlimit (0.0f, 255.0f, v * a) + 0.5f); };
    return ((uint32_t) (a * 255.0f + 0.5f) << 24) | (ch (r) << 16) | (ch (g) << 8) | ch (b);
}

inline void writePixel (juce::Image::BitmapData& bd, int x, int y, uint32_t argb) noexcept
{
    *reinterpret_cast<uint32_t*> (bd.getPixelPointer (x, y)) = argb;
}
} // namespace

// --------------------------------------------------------------------------------------------
std::shared_ptr<const PlanetMaps> loadPlanetMaps (int planetIndex)
{
    static std::map<int, std::shared_ptr<const PlanetMaps>> cache;
    static std::deque<int> lru;

    planetIndex = juce::jlimit (0, kNumPlanets - 1, planetIndex);
    if (auto it = cache.find (planetIndex); it != cache.end())
        return it->second;

    auto m = std::make_shared<PlanetMaps>();
    const juce::String id (planetInfo (planetIndex).id);

    auto alb = loadResource (id + "_albedo_jpg");
    // Limit the decoded Blue Marble texture to the detail visible on the largest globe.
    if (alb.isValid() && alb.getWidth() > 2048)
        alb = alb.rescaled (2048, 1024, juce::Graphics::mediumResamplingQuality);
    if (alb.isValid())
    {
        m->w = alb.getWidth();
        m->h = alb.getHeight();
        m->albedo.resize ((size_t) (m->w * m->h));
        const juce::Image::BitmapData bd (alb, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < m->h; ++y)
            for (int x = 0; x < m->w; ++x)
            {
                const auto c = bd.getPixelColour (x, y);
                m->albedo[(size_t) (y * m->w + x)] = ((uint32_t) c.getRed() << 16) | ((uint32_t) c.getGreen() << 8) | c.getBlue();
            }
    }
    else
    {
        m->w = 64; m->h = 32;
        m->albedo.assign ((size_t) (m->w * m->h), 0x808080u);
    }

    auto cl = loadResource (id + "_clouds_jpg");
    if (cl.isValid())
        toGrey (cl.rescaled (m->w, m->h, juce::Graphics::mediumResamplingQuality), m->cw, m->ch, m->clouds);
    auto em = loadResource (id + "_emission_jpg");
    if (em.isValid()) toGrey (em, m->ew, m->eh, m->emission);

    cache[planetIndex] = m;
    lru.push_back (planetIndex);
    while (lru.size() > 4)
    {
        cache.erase (lru.front());
        lru.pop_front();
    }
    return m;
}

// --------------------------------------------------------------------------------------------
void PlanetRenderer::setup (int planetIndex, int diameterPx)
{
    planetIndex = juce::jlimit (0, kNumPlanets - 1, planetIndex);
    diameterPx = juce::jmax (8, diameterPx);
    if (planetIndex == index && diameterPx == diam && surface.isValid())
        return;
    index = planetIndex;
    diam = diameterPx;
    build();
}

void PlanetRenderer::build()
{
    const auto& info = planetInfo (index);
    maps = loadPlanetMaps (index);
    const juce::String id (info.id);

    const float R = (float) diam * 0.5f;
    const bool hasRing = info.ringOuter > 0.0f;
    const float extent = hasRing ? juce::jmax (1.24f, info.ringOuter + 0.05f) : 1.24f;
    canvas = (int) std::ceil (2.0f * R * extent) + 4;
    const float c = (float) canvas * 0.5f;

    // orientation: planet -> view = Rz(tilt) * Rx(elevation)
    float disp = std::fmod (info.tiltDeg, 180.0f);
    if (disp > 90.0f) disp -= 180.0f;
    const float tz = juce::degreesToRadians (disp);
    const float el = juce::degreesToRadians (hasRing ? 21.0f : 14.0f);
    const float cz = std::cos (tz), sz = std::sin (tz), ce = std::cos (el), se = std::sin (el);
    const float Nx = -sz * ce, Ny = cz * ce, Nz = se;   // spin axis in view space

    float Lx = -0.62f, Ly = 0.30f, Lz = 0.72f;
    {
        const float l = std::sqrt (Lx * Lx + Ly * Ly + Lz * Lz);
        Lx /= l; Ly /= l; Lz /= l;
    }
    float Hx = Lx, Hy = Ly, Hz = Lz + 1.0f;
    {
        const float l = std::sqrt (Hx * Hx + Hy * Hy + Hz * Hz);
        Hx /= l; Hy /= l; Hz /= l;
    }

    const juce::Colour atmoC ((juce::uint32) info.atmosphere);
    atmo = atmoC.withAlpha (1.0f);
    const float atmoA = atmoC.getFloatAlpha();
    spinRate = 0.012f * info.spin;
    cloudRate = 0.012f * (info.hasClouds ? info.cloudSpin : info.spin);
    emissionAmt = info.emission;

    const juce::Colour ringC ((juce::uint32) info.ringColour);
    const float ringA = ringC.getFloatAlpha() > 0.0f ? ringC.getFloatAlpha() : 0.85f;
    const float NdotL = Nx * Lx + Ny * Ly + Nz * Lz;
    const float ringLit = 0.35f + 0.65f * std::abs (NdotL);
    const int ringType = id == "saturn" ? 1 : (id == "uranus" ? 2 : 0);

    // ---- per-pixel sphere mapping and static lighting
    pix.clear();
    const auto& m = *maps;
    for (int py = 0; py < canvas; ++py)
    {
        const float y = -((float) py + 0.5f - c) / R;
        for (int px = 0; px < canvas; ++px)
        {
            const float x = ((float) px + 0.5f - c) / R;
            const float r2 = x * x + y * y;
            const float rpix = std::sqrt (r2) * R;
            const float cover = clamp01f (R - rpix + 0.5f);
            if (cover <= 0.0f) continue;

            const float r2c = juce::jmin (r2, 0.9995f);
            float nx = x, ny = y, nz = std::sqrt (1.0f - r2c);
            const float nl = std::sqrt (nx * nx + ny * ny + nz * nz);
            nx /= nl; ny /= nl; nz /= nl;

            const float pxp = cz * nx + sz * ny;
            const float pyp = -sz * ce * nx + cz * ce * ny + se * nz;
            const float pzp = sz * se * nx - cz * se * ny + ce * nz;
            const float lat = std::asin (juce::jlimit (-1.0f, 1.0f, pyp));
            const float lon = std::atan2 (pxp, pzp);

            Px p;
            p.x = px; p.y = py;
            p.u0 = (lon / (2.0f * kPi) + 0.5f) * (float) m.w;
            p.v = juce::jlimit (0.0f, (float) m.h - 1.001f, (0.5f - lat / kPi) * (float) m.h - 0.5f);

            const float ndl = nx * Lx + ny * Ly + nz * Lz;
            float light = clamp01f (ndl + 0.035f);
            light = std::pow (light, 0.85f) * (1.0f - 0.12f * (1.0f - nz) * (1.0f - nz));
            p.light = 0.016f + 0.984f * light;
            p.night = 1.0f - smooth (-0.15f, 0.2f, ndl);
            p.spec = info.sea > 0.0f ? std::pow (juce::jmax (0.0f, nx * Hx + ny * Hy + nz * Hz), 48.0f) * info.sea : 0.0f;
            p.rim = atmoA * std::pow (1.0f - nz, 2.2f) * clamp01f (0.3f + 0.9f * (ndl + 0.25f));
            p.cover = cover;

            if (hasRing)
            {
                const float nd = Nx * nx + Ny * ny + Nz * nz;
                if (std::abs (NdotL) > 1.0e-4f)
                {
                    const float s = -nd / NdotL;
                    if (s > 0.0f)
                    {
                        const float qx = nx + s * Lx, qy = ny + s * Ly, qz = nz + s * Lz;
                        const float rq = std::sqrt (qx * qx + qy * qy + qz * qz);
                        p.light *= 1.0f - 0.8f * ringDensity (ringType, rq, info.ringInner, info.ringOuter) * ringA;
                    }
                }
            }
            pix.push_back (p);
        }
    }

    surface = juce::Image (juce::Image::ARGB, canvas, canvas, true, juce::SoftwareImageType());

    // ---- rings: far half behind the planet, near half in front (2x2 supersampled)
    ringBack = {};
    ringFront = {};
    if (hasRing)
    {
        juce::Image back (juce::Image::ARGB, canvas, canvas, true, juce::SoftwareImageType());
        juce::Image front (juce::Image::ARGB, canvas, canvas, true, juce::SoftwareImageType());
        {
            juce::Image::BitmapData bb (back, juce::Image::BitmapData::writeOnly);
            juce::Image::BitmapData bf (front, juce::Image::BitmapData::writeOnly);
            const float rc = ringC.getFloatRed() * 255.0f, gc = ringC.getFloatGreen() * 255.0f, bc = ringC.getFloatBlue() * 255.0f;
            for (int py = 0; py < canvas; ++py)
                for (int px = 0; px < canvas; ++px)
                {
                    float aF = 0.0f, aB = 0.0f, lumF = 0.0f, lumB = 0.0f;
                    for (int s = 0; s < 4; ++s)
                    {
                        const float x = ((float) px + 0.25f + 0.5f * (float) (s & 1) - c) / R;
                        const float y = -((float) py + 0.25f + 0.5f * (float) (s >> 1) - c) / R;
                        const float z = -(Nx * x + Ny * y) / Nz;
                        const float rr = std::sqrt (x * x + y * y + z * z);
                        const float d = ringDensity (ringType, rr, info.ringInner, info.ringOuter);
                        if (d <= 0.0f) continue;
                        float lit = ringLit * (0.85f + 0.3f * (0.5f + 0.5f * std::sin (rr * 61.0f)));
                        const float t = x * Lx + y * Ly + z * Lz;
                        if (t < 0.0f && rr * rr - t * t < 1.0f) lit *= 0.1f;
                        if (z > 0.0f) { aF += d * ringA * 0.25f; lumF += lit * 0.25f * d; }
                        else          { aB += d * ringA * 0.25f; lumB += lit * 0.25f * d; }
                    }
                    if (aF > 0.0f)
                    {
                        const float l = lumF / juce::jmax (1.0e-4f, aF / ringA);
                        writePixel (bf, px, py, packPremul (rc * l, gc * l, bc * l, aF));
                    }
                    if (aB > 0.0f)
                    {
                        const float l = lumB / juce::jmax (1.0e-4f, aB / ringA);
                        writePixel (bb, px, py, packPremul (rc * l, gc * l, bc * l, aB));
                    }
                }
        }
        ringBack = back;
        ringFront = front;
    }

    // ---- atmosphere halo outside the disc
    halo = {};
    {
        juce::Image h (juce::Image::ARGB, canvas, canvas, true, juce::SoftwareImageType());
        const float strength = atmoA > 0.0f ? atmoA : 0.12f;
        const juce::Colour hc = atmoA > 0.0f ? atmo : juce::Colour (0xffbfd4ff);
        const float l2 = std::sqrt (Lx * Lx + Ly * Ly);
        juce::Image::BitmapData bd (h, juce::Image::BitmapData::writeOnly);
        for (int py = 0; py < canvas; ++py)
            for (int px = 0; px < canvas; ++px)
            {
                const float x = ((float) px + 0.5f - c) / R;
                const float y = -((float) py + 0.5f - c) / R;
                const float r = std::sqrt (x * x + y * y);
                if (r < 0.97f || r > 1.24f) continue;
                const float side = clamp01f (0.18f + 0.82f * (0.5f + 0.5f * (x * Lx + y * Ly) / (juce::jmax (r, 1.0e-4f) * l2)));
                float a = strength * std::exp (-(juce::jmax (r, 1.0f) - 1.0f) / 0.05f) * side * side;
                if (r < 1.0f) a *= smooth (0.97f, 1.0f, r);
                if (a < 0.004f) continue;
                writePixel (bd, px, py, packPremul (hc.getFloatRed() * 255.0f, hc.getFloatGreen() * 255.0f, hc.getFloatBlue() * 255.0f, a));
            }
        halo = h;
    }

    lastTime = -1.0;
}

void PlanetRenderer::renderSurface (double time, double turns)
{
    if (time == lastTime && turns == lastTurns) return;
    lastTurns = turns;
    lastTime = time;

    const auto& m = *maps;
    const int W = m.w, H = m.h;
    const bool earth = index == 2;
    const auto longitude = [=] (float rate)
    {
        // Positive world rotation moves visible features eastward. Keep cloud and surface
        // coordinates in range even during negative drags and retrograde rotations.
        const double phase = (earth ? 0.055 : 0.0) - turns - time * (double) rate;
        return (float) ((phase - std::floor (phase)) * (double) W);
    };
    const float su = longitude (spinRate);
    const bool hasClouds = ! m.clouds.empty() && m.cw == W && m.ch == H;
    const float cu = longitude (cloudRate);
    const bool hasEm = ! m.emission.empty() && emissionAmt > 0.0f;
    const float ex = hasEm ? (float) m.ew / (float) W : 0.0f;
    const float ey = hasEm ? (float) m.eh / (float) H : 0.0f;

    const juce::String id (planetInfo (index).id);
    float cr = 245.0f, cg = 246.0f, cb = 250.0f, cloudOpacity = 0.92f;
    if (earth) cloudOpacity = 0.58f;
    if (id == "titan") { cr = 222.0f; cg = 160.0f; cb = 80.0f; cloudOpacity = 0.6f; }
    if (id == "gj1214b") { cr = 214.0f; cg = 224.0f; cb = 230.0f; }
    float er = 255.0f, eg = 120.0f, eb = 35.0f;
    if (id == "poltergeist") { er = 90.0f; eg = 255.0f; eb = 190.0f; }
    const float ar = atmo.getFloatRed() * 255.0f, ag = atmo.getFloatGreen() * 255.0f, ab = atmo.getFloatBlue() * 255.0f;

    juce::Image::BitmapData bd (surface, juce::Image::BitmapData::writeOnly);
    const uint32_t* alb = m.albedo.data();
    for (const auto& p : pix)
    {
        float u = p.u0 + su;
        while (u >= (float) W) u -= (float) W;
        while (u < 0.0f) u += (float) W;
        int x0 = (int) u;
        const float fx = u - (float) x0;
        if (x0 >= W) x0 = W - 1;
        const int x1 = x0 + 1 == W ? 0 : x0 + 1;
        const int y0 = (int) p.v;
        const float fy = p.v - (float) y0;
        const int y1 = y0 + 1 < H ? y0 + 1 : y0;

        const uint32_t a00 = alb[y0 * W + x0], a01 = alb[y0 * W + x1], a10 = alb[y1 * W + x0], a11 = alb[y1 * W + x1];
        const float w00 = (1.0f - fx) * (1.0f - fy), w01 = fx * (1.0f - fy), w10 = (1.0f - fx) * fy, w11 = fx * fy;
        float r = (float) ((a00 >> 16) & 255) * w00 + (float) ((a01 >> 16) & 255) * w01 + (float) ((a10 >> 16) & 255) * w10 + (float) ((a11 >> 16) & 255) * w11;
        float g = (float) ((a00 >> 8) & 255) * w00 + (float) ((a01 >> 8) & 255) * w01 + (float) ((a10 >> 8) & 255) * w10 + (float) ((a11 >> 8) & 255) * w11;
        float b = (float) (a00 & 255) * w00 + (float) (a01 & 255) * w01 + (float) (a10 & 255) * w10 + (float) (a11 & 255) * w11;

        float spec = p.spec;
        if (earth)
        {
            // Reduce glare over land and bring out the deep blue of open water.
            const float ocean = clamp01f ((b - r - 9.0f) * 0.04f);
            spec *= 0.18f * ocean;
            r += ocean * 6.0f;
            g += ocean * 22.0f;
            b += ocean * 42.0f;
        }
        if (hasClouds)
        {
            float uc = p.u0 + cu;
            while (uc >= (float) W) uc -= (float) W;
            int c0 = (int) uc;
            const float fc = uc - (float) c0;
            if (c0 >= W) c0 = W - 1;
            const int c1 = c0 + 1 == W ? 0 : c0 + 1;
            const uint8_t* cl = m.clouds.data();
            const float cv = ((float) cl[y0 * W + c0] * (1.0f - fc) + (float) cl[y0 * W + c1] * fc) * (1.0f - fy)
                           + ((float) cl[y1 * W + c0] * (1.0f - fc) + (float) cl[y1 * W + c1] * fc) * fy;
            const float a = cv * (1.0f / 255.0f) * cloudOpacity;
            r += (cr - r) * a;
            g += (cg - g) * a;
            b += (cb - b) * a;
        }

        const float l = earth ? 0.04f + 1.09f * p.light : p.light;
        r = r * l + spec * 235.0f + ar * p.rim;
        g = g * l + spec * 238.0f + ag * p.rim;
        b = b * l + spec * 245.0f + ab * p.rim;

        if (hasEm)
        {
            const int exi = juce::jlimit (0, m.ew - 1, (int) (u * ex));
            const int eyi = juce::jlimit (0, m.eh - 1, (int) (p.v * ey));
            const float e = (float) m.emission[(size_t) (eyi * m.ew + exi)] * (1.0f / 255.0f) * emissionAmt * (0.25f + 0.75f * p.night);
            r += er * e;
            g += eg * e;
            b += eb * e;
        }
        writePixel (bd, p.x, p.y, packPremul (r, g, b, p.cover));
    }
}

void PlanetRenderer::draw (juce::Graphics& g, juce::Point<float> c, double time, float glow, double turns)
{
    if (! surface.isValid()) return;
    renderSurface (time, turns);
    const int x = juce::roundToInt (c.x - (float) canvas * 0.5f);
    const int y = juce::roundToInt (c.y - (float) canvas * 0.5f);
    g.setOpacity (1.0f);   // images take the alpha of the current colour
    if (halo.isValid())
    {
        g.setOpacity (juce::jlimit (0.0f, 1.0f, 0.7f + 0.3f * glow));
        g.drawImageAt (halo, x, y);
        g.setOpacity (1.0f);
    }
    if (ringBack.isValid()) g.drawImageAt (ringBack, x, y);
    g.drawImageAt (surface, x, y);
    if (ringFront.isValid()) g.drawImageAt (ringFront, x, y);
}

juce::Image PlanetRenderer::snapshot (int planetIndex, int diameterPx, double time)
{
    PlanetRenderer r;
    r.setup (planetIndex, diameterPx);
    juce::Image img (juce::Image::ARGB, r.canvasSize(), r.canvasSize(), true);
    juce::Graphics g (img);
    r.draw (g, { (float) r.canvasSize() * 0.5f, (float) r.canvasSize() * 0.5f }, time, 0.0f);
    return img;
}

} // namespace planets
