#pragma once

#include "Common.h"
#include "Params.h"
#include "Modulators.h"

namespace planets
{
/** One routing of the modulation matrix. */
struct ModSlot
{
    int src = msNone;       // ModSrc
    int aux = msNone;       // optional scaler source ("via")
    int dest = -1;          // parameter index in the registry
    float amount = 0.0f;    // -1..1, in normalised parameter space
    float curve = 0.0f;     // -1..1 response curve of the source
    bool bipolar = false;   // map source 0..1 to -1..1
};

/** Lock-free storage of the matrix. Written on the message thread, read on the audio thread. */
class ModMatrix
{
public:
    ModMatrix() { clear(); }

    ModSlot get (int i) const noexcept
    {
        const auto& s = slots[(size_t) i];
        ModSlot m;
        m.src = s.src.load (std::memory_order_relaxed);
        m.aux = s.aux.load (std::memory_order_relaxed);
        m.dest = s.dest.load (std::memory_order_relaxed);
        m.amount = s.amount.load (std::memory_order_relaxed);
        m.curve = s.curve.load (std::memory_order_relaxed);
        m.bipolar = s.bipolar.load (std::memory_order_relaxed) != 0;
        return m;
    }

    void set (int i, const ModSlot& m) noexcept
    {
        if (i < 0 || i >= kNumSlots) return;
        auto& s = slots[(size_t) i];
        s.src.store (m.src); s.aux.store (m.aux); s.dest.store (m.dest);
        s.amount.store (m.amount); s.curve.store (m.curve); s.bipolar.store (m.bipolar ? 1 : 0);
        version.fetch_add (1);
    }

    void setAmount (int i, float a) noexcept { slots[(size_t) i].amount.store (clampf (a, -1.0f, 1.0f)); version.fetch_add (1); }

    void clear() noexcept
    {
        for (int i = 0; i < kNumSlots; ++i) set (i, ModSlot());
    }

    void remove (int i) noexcept { set (i, ModSlot()); }

    bool isUsed (int i) const noexcept
    {
        return slots[(size_t) i].src.load() != msNone && slots[(size_t) i].dest.load() >= 0;
    }

    int findFree() const noexcept
    {
        for (int i = 0; i < kNumSlots; ++i)
            if (! isUsed (i)) return i;
        return -1;
    }

    int find (int src, int dest) const noexcept
    {
        for (int i = 0; i < kNumSlots; ++i)
            if (slots[(size_t) i].src.load() == src && slots[(size_t) i].dest.load() == dest) return i;
        return -1;
    }

    /** Adds or updates a routing; returns the slot index or -1 when full. */
    int connect (int src, int dest, float amount, bool bipolar = false, int aux = msNone, float curve = 0.0f) noexcept
    {
        int i = find (src, dest);
        if (i < 0) i = findFree();
        if (i < 0) return -1;
        ModSlot m; m.src = src; m.dest = dest; m.amount = amount; m.bipolar = bipolar; m.aux = aux; m.curve = curve;
        set (i, m);
        return i;
    }

    juce::ValueTree toTree() const
    {
        juce::ValueTree t ("MATRIX");
        const auto& reg = ParamRegistry::get();
        for (int i = 0; i < kNumSlots; ++i)
        {
            if (! isUsed (i)) continue;
            const auto m = get (i);
            juce::ValueTree s ("SLOT");
            s.setProperty ("src", m.src, nullptr);
            s.setProperty ("aux", m.aux, nullptr);
            s.setProperty ("dest", reg.def (m.dest).id, nullptr);
            s.setProperty ("amt", m.amount, nullptr);
            s.setProperty ("curve", m.curve, nullptr);
            s.setProperty ("bi", m.bipolar, nullptr);
            t.appendChild (s, nullptr);
        }
        return t;
    }

    void fromTree (const juce::ValueTree& t)
    {
        clear();
        if (! t.isValid()) return;
        const auto& reg = ParamRegistry::get();
        int i = 0;
        for (auto s : t)
        {
            if (i >= kNumSlots) break;
            ModSlot m;
            m.src = juce::jlimit (0, kNumModSrc - 1, (int) s.getProperty ("src", 0));
            m.aux = juce::jlimit (0, kNumModSrc - 1, (int) s.getProperty ("aux", 0));
            m.dest = reg.find (s.getProperty ("dest").toString());
            m.amount = (float) s.getProperty ("amt", 0.0f);
            m.curve = (float) s.getProperty ("curve", 0.0f);
            m.bipolar = (bool) s.getProperty ("bi", false);
            if (m.dest >= 0 && reg.def (m.dest).modulatable)
                set (i++, m);
        }
    }

    std::atomic<int> version { 0 };

private:
    struct AtomicSlot
    {
        std::atomic<int> src { msNone }, aux { msNone }, dest { -1 }, bipolar { 0 };
        std::atomic<float> amount { 0.0f }, curve { 0.0f };
    };
    std::array<AtomicSlot, kNumSlots> slots;
};

// --------------------------------------------------------------------------------------------
// Editable LFO shapes (double-buffered tables).
// --------------------------------------------------------------------------------------------
class LfoShapes
{
public:
    LfoShapes()
    {
        for (int i = 0; i < kNumLfos; ++i)
        {
            for (auto& t : tables[(size_t) i]) t.assign ((size_t) kLfoTableSize, 0.5f);
            cur[(size_t) i].store (0);
            setPoints (i, library (0));
        }
    }

    const float* table (int lfo) const noexcept
    {
        return tables[(size_t) lfo][(size_t) cur[(size_t) lfo].load (std::memory_order_acquire)].data();
    }

    void setPoints (int lfo, std::vector<LfoPoint> pts)
    {
        if (lfo < 0 || lfo >= kNumLfos) return;
        std::stable_sort (pts.begin(), pts.end(), [] (const LfoPoint& a, const LfoPoint& b) { return a.x < b.x; });
        if (pts.size() < 2) pts = library (0);
        pts.front().x = 0.0f;
        pts.back().x = 1.0f;
        {
            const juce::SpinLock::ScopedLockType sl (lock);
            points[(size_t) lfo] = pts;
        }
        const int back = 1 - cur[(size_t) lfo].load();
        renderLfoShape (pts, tables[(size_t) lfo][(size_t) back].data(), kLfoTableSize);
        cur[(size_t) lfo].store (back, std::memory_order_release);
        version.fetch_add (1);
    }

    std::vector<LfoPoint> getPoints (int lfo) const
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        return points[(size_t) lfo];
    }

    juce::ValueTree toTree() const
    {
        juce::ValueTree t ("LFOS");
        for (int i = 0; i < kNumLfos; ++i)
        {
            juce::ValueTree l ("LFO");
            juce::String s;
            for (auto& p : getPoints (i))
                s << juce::String (p.x, 4) << "," << juce::String (p.y, 4) << "," << juce::String (p.curve, 3) << ";";
            l.setProperty ("pts", s, nullptr);
            t.appendChild (l, nullptr);
        }
        return t;
    }

    void fromTree (const juce::ValueTree& t)
    {
        for (int i = 0; i < kNumLfos; ++i)
        {
            auto l = t.isValid() ? t.getChild (i) : juce::ValueTree();
            setPoints (i, l.isValid() ? parse (l.getProperty ("pts").toString()) : library (0));
        }
    }

    static std::vector<LfoPoint> parse (const juce::String& s)
    {
        std::vector<LfoPoint> pts;
        for (auto& tok : juce::StringArray::fromTokens (s, ";", ""))
        {
            auto v = juce::StringArray::fromTokens (tok, ",", "");
            if (v.size() >= 2)
                pts.push_back ({ clamp01 (v[0].getFloatValue()), clamp01 (v[1].getFloatValue()),
                                 v.size() > 2 ? clampf (v[2].getFloatValue(), -1.0f, 1.0f) : 0.0f });
        }
        return pts;
    }

    static const juce::StringArray& libraryNames()
    {
        static const juce::StringArray n { "Sine", "Triangle", "Saw Down", "Saw Up", "Square", "Pulse 25", "Pump",
                                           "Exp Decay", "Exp Rise", "Stairs 4", "Stairs 8", "Bounce", "Hump",
                                           "Gate 1/16", "Trance", "Wobble", "S-Curve", "Twin Peaks", "Spike", "Orbit" };
        return n;
    }

    /** Library of shapes used by the editor and the factory presets. */
    static std::vector<LfoPoint> library (int index)
    {
        switch (index)
        {
            case 0:  return { { 0, 0.5f, 0.5f }, { 0.25f, 1, -0.5f }, { 0.5f, 0.5f, 0.5f }, { 0.75f, 0, -0.5f }, { 1, 0.5f, 0 } };
            case 1:  return { { 0, 0, 0 }, { 0.5f, 1, 0 }, { 1, 0, 0 } };
            case 2:  return { { 0, 1, 0 }, { 1, 0, 0 } };
            case 3:  return { { 0, 0, 0 }, { 1, 1, 0 } };
            case 4:  return { { 0, 1, 0 }, { 0.5f, 1, 0 }, { 0.5f, 0, 0 }, { 1, 0, 0 } };
            case 5:  return { { 0, 1, 0 }, { 0.25f, 1, 0 }, { 0.25f, 0, 0 }, { 1, 0, 0 } };
            case 6:  return { { 0, 0, 0.7f }, { 0.45f, 1, 0 }, { 1, 1, 0 } };                         // sidechain pump
            case 7:  return { { 0, 1, -0.75f }, { 1, 0, 0 } };
            case 8:  return { { 0, 0, 0.75f }, { 1, 1, 0 } };
            case 9:  return { { 0, 0, 0 }, { 0.25f, 0, 0 }, { 0.25f, 0.33f, 0 }, { 0.5f, 0.33f, 0 }, { 0.5f, 0.66f, 0 },
                              { 0.75f, 0.66f, 0 }, { 0.75f, 1, 0 }, { 1, 1, 0 } };
            case 10:
            {
                std::vector<LfoPoint> p;
                for (int i = 0; i < 8; ++i)
                {
                    const float y = (float) i / 7.0f;
                    p.push_back ({ (float) i / 8.0f, y, 0 });
                    p.push_back ({ (float) (i + 1) / 8.0f, y, 0 });
                }
                return p;
            }
            case 11: return { { 0, 1, 0.6f }, { 0.35f, 0, -0.6f }, { 0.55f, 0.55f, 0.6f }, { 0.75f, 0, -0.6f }, { 0.88f, 0.25f, 0.6f }, { 1, 0, 0 } };
            case 12: return { { 0, 0, -0.6f }, { 0.5f, 1, 0.6f }, { 1, 0, 0 } };
            case 13:
            {
                std::vector<LfoPoint> p;
                for (int i = 0; i < 4; ++i)
                {
                    const float x = (float) i / 4.0f;
                    p.push_back ({ x, 1, 0 });
                    p.push_back ({ x + 0.15f, 1, 0 });
                    p.push_back ({ x + 0.15f, 0, 0 });
                    p.push_back ({ x + 0.25f, 0, 0 });
                }
                return p;
            }
            case 14: return { { 0, 1, 0 }, { 0.1f, 1, 0 }, { 0.1f, 0, 0 }, { 0.25f, 0, 0 }, { 0.25f, 1, 0 }, { 0.4f, 1, 0 }, { 0.4f, 0, 0 },
                              { 0.5f, 0, 0 }, { 0.5f, 1, 0 }, { 0.55f, 1, 0 }, { 0.55f, 0, 0 }, { 0.625f, 0, 0 }, { 0.625f, 1, 0 },
                              { 0.85f, 1, 0 }, { 0.85f, 0, 0 }, { 1, 0, 0 } };
            case 15: return { { 0, 0, -0.8f }, { 0.3f, 1, 0.8f }, { 0.5f, 0.15f, -0.5f }, { 0.75f, 0.85f, 0.5f }, { 1, 0, 0 } };
            case 16: return { { 0, 0, -0.9f }, { 0.5f, 0.5f, 0.9f }, { 1, 1, 0 } };
            case 17: return { { 0, 0, 0.5f }, { 0.2f, 1, -0.5f }, { 0.4f, 0.2f, 0.5f }, { 0.6f, 0.9f, -0.5f }, { 0.8f, 0.1f, 0 }, { 1, 0, 0 } };
            case 18: return { { 0, 0, 0 }, { 0.05f, 1, -0.85f }, { 0.4f, 0, 0 }, { 1, 0, 0 } };
            case 19: return { { 0, 0.5f, 0.35f }, { 0.15f, 1, -0.35f }, { 0.5f, 0.55f, 0.35f }, { 0.62f, 0, -0.35f }, { 1, 0.5f, 0 } };
            default: break;
        }
        return library (0);
    }

    std::atomic<int> version { 0 };

private:
    std::array<std::array<std::vector<float>, 2>, kNumLfos> tables;
    std::array<std::atomic<int>, kNumLfos> cur;
    std::array<std::vector<LfoPoint>, kNumLfos> points;
    mutable juce::SpinLock lock;
};

} // namespace planets
