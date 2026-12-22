// Offline tool: renders presets, analyses them and takes UI screenshots.
#include "PluginProcessor.h"
#include "lab/Lab.h"
#include "PluginEditor.h"
#include "planets/PlanetRenderer.h"
#include "presets/HeadlessSynth.h"
#include "engine/ModMatrix.h"
#include "ui/KnobRenderer.h"
#include "ui/Browser.h"
#include "ui/LabPage.h"
#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#endif

using namespace planets;

namespace
{
struct Note { double start, len; int note; float vel; };

// A transport that starts at bar 1 for every render, so tempo-synced LFOs, orbits, gates and the
// arpeggiator line up the same way whatever was rendered before.
struct RenderHead : juce::AudioPlayHead
{
    double ppq = 0.0, bpm = 120.0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (bpm);
        p.setPpqPosition (ppq);
        p.setIsPlaying (true);
        return p;
    }
};
RenderHead renderHead;

std::vector<Note> phraseFor (const juce::String& cat)
{
    std::vector<Note> n;
    if (cat == "Basses")
    {
        const int seq[] = { 36, 36, 39, 36, 41, 36, 43, 34 };
        for (int i = 0; i < 8; ++i) n.push_back ({ i * 0.5, 0.42, seq[i], i % 2 ? 0.7f : 0.95f });
        n.push_back ({ 4.2, 1.6, 31, 0.9f });
    }
    else if (cat == "Arps")
    {
        // a held chord: the arpeggiator and the gates make the rhythm
        const int chord[] = { 48, 55, 60, 63, 67 };
        for (int c : chord) n.push_back ({ 0.0, 4.0, c, 0.85f });
    }
    else if (cat == "FX")
    {
        n.push_back ({ 0.0, 4.0, 48, 0.9f });
    }
    else if (cat == "Leads" || cat == "Plucks" || cat == "Keys")
    {
        const int seq[] = { 60, 63, 67, 70, 72, 70, 67, 63 };
        for (int i = 0; i < 8; ++i) n.push_back ({ i * 0.375, 0.3, seq[i], 0.85f });
        n.push_back ({ 3.2, 1.8, 67, 0.9f });
        n.push_back ({ 3.2, 1.8, 72, 0.8f });
    }
    else
    {
        const int chord[] = { 48, 55, 60, 63, 67 };
        for (int c : chord) n.push_back ({ 0.0, 4.5, c, 0.8f });
    }
    return n;
}

struct Stats
{
    float peakDb = -120, rmsDb = -120, loudDb = -120, dc = 0, centroidStd = 0, levelStd = 0, corr = 1, cpu = 0, tailDb = -120;
    bool bad = false;
};

Stats analyse (const juce::AudioBuffer<float>& b, double sr, double heldEnd)
{
    Stats s;
    const int N = b.getNumSamples();
    const float* L = b.getReadPointer (0);
    const float* R = b.getReadPointer (1);
    double sum2 = 0, sumDc = 0, sLR = 0, sLL = 0, sRR = 0;
    const int heldN = std::min (N, (int) (heldEnd * sr));
    float pk = 0;
    for (int i = 0; i < N; ++i)
    {
        if (! std::isfinite (L[i]) || ! std::isfinite (R[i])) { s.bad = true; continue; }
        pk = std::max (pk, std::max (std::abs (L[i]), std::abs (R[i])));
        sum2 += 0.5 * (L[i] * L[i] + R[i] * R[i]);
        sumDc += 0.5 * (L[i] + R[i]);
        sLR += L[i] * R[i]; sLL += L[i] * L[i]; sRR += R[i] * R[i];
    }
    s.peakDb = gainToDb (pk);
    s.rmsDb = gainToDb ((float) std::sqrt (sum2 / std::max (1, heldN)));
    s.dc = (float) (sumDc / std::max (1, N));
    s.corr = (float) (sLR / std::sqrt (std::max (1e-12, sLL * sRR)));
    {
        // short-term loudness (LUFS-like): ITU-R BS.1770 K-weighting, 400 ms windows every 100 ms over the
        // played part plus half a second, 90th percentile. K-weighting makes a bass and a lead at the same
        // value sound about equally loud, so the library can be gain-staged to one common target.
        struct Biquad { double b0, b1, b2, a1, a2, z1 = 0, z2 = 0;
                        double run (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; } };
        auto shelf = [sr]
        {
            const double G = 3.999843853973347, Q = 0.7071752369554196, fc = 1681.974450955533;
            const double K = std::tan (juce::MathConstants<double>::pi * fc / sr), Vh = std::pow (10.0, G / 20.0);
            const double Vb = std::pow (Vh, 0.4996667741545416), a0 = 1.0 + K / Q + K * K;
            return Biquad { (Vh + Vb * K / Q + K * K) / a0, 2.0 * (K * K - Vh) / a0, (Vh - Vb * K / Q + K * K) / a0,
                            2.0 * (K * K - 1.0) / a0, (1.0 - K / Q + K * K) / a0 };
        };
        auto highpass = [sr]
        {
            const double Q = 0.5003270373238773, fc = 38.13547087602444;
            const double K = std::tan (juce::MathConstants<double>::pi * fc / sr), a0 = 1.0 + K / Q + K * K;
            return Biquad { 1.0, -2.0, 1.0, 2.0 * (K * K - 1.0) / a0, (1.0 - K / Q + K * K) / a0 };
        };
        const int endN = std::min (N, heldN + (int) (0.5 * sr));
        std::vector<double> kw ((size_t) N);
        Biquad sL = shelf(), hL = highpass(), sR = shelf(), hR = highpass();
        for (int i = 0; i < N; ++i)
        {
            const double l = std::isfinite (L[i]) ? L[i] : 0.0, r = std::isfinite (R[i]) ? R[i] : 0.0;
            const double kl = hL.run (sL.run (l)), kr = hR.run (sR.run (r));
            kw[(size_t) i] = kl * kl + kr * kr;
        }
        const int win = (int) (0.4 * sr), hop = (int) (0.1 * sr);
        std::vector<float> st;
        for (int s0 = 0; s0 + win <= endN; s0 += hop)
        {
            double e = 0;
            for (int i = s0; i < s0 + win; ++i) e += kw[(size_t) i];
            st.push_back ((float) (-0.691 + 10.0 * std::log10 (std::max (1.0e-12, e / win))));
        }
        if (! st.empty())
        {
            std::sort (st.begin(), st.end());
            s.loudDb = st[(size_t) std::min ((int) st.size() - 1, (int) (0.9 * (double) st.size()))];
        }
        // loudness of the last half second, on the same scale: long after the notes end, a tail that is
        // still near the played level is runaway feedback
        const int t0 = std::max (0, N - (int) (0.5 * sr));
        double e = 0;
        for (int i = t0; i < N; ++i) e += kw[(size_t) i];
        s.tailDb = (float) (-0.691 + 10.0 * std::log10 (std::max (1.0e-12, e / std::max (1, N - t0))));
    }

    // spectral centroid + level per 2048-sample frame over the held part
    juce::dsp::FFT fft (11);
    std::vector<float> buf (4096);
    std::vector<double> cents, levels;
    for (int start = (int) (0.15 * sr); start + 2048 < heldN; start += 1024)
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        double e = 0;
        for (int i = 0; i < 2048; ++i)
        {
            const float w = 0.5f - 0.5f * std::cos (2.0f * 3.14159265f * (float) i / 2047.0f);
            const float x = 0.5f * (L[start + i] + R[start + i]);
            buf[(size_t) i] = x * w;
            e += x * x;
        }
        fft.performFrequencyOnlyForwardTransform (buf.data());
        double num = 0, den = 0;
        for (int k = 1; k < 1024; ++k) { const double f = k * sr / 2048.0; num += f * buf[(size_t) k]; den += buf[(size_t) k]; }
        if (den > 1e-6 && e > 1e-7)
        {
            cents.push_back (std::log2 (std::max (20.0, num / den)));
            levels.push_back (10.0 * std::log10 (e / 2048.0));
        }
    }
    auto sd = [] (const std::vector<double>& v)
    {
        if (v.size() < 2) return 0.0;
        double m = 0; for (double x : v) m += x; m /= (double) v.size();
        double q = 0; for (double x : v) q += (x - m) * (x - m);
        return std::sqrt (q / (double) v.size());
    };
    s.centroidStd = (float) sd (cents);
    s.levelStd = (float) sd (levels);
    return s;
}

void writeWav (const juce::AudioBuffer<float>& b, double sr, const juce::File& f)
{
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
    if (os == nullptr) return;
    auto opts = juce::AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (2).withBitsPerSample (16);
    if (auto w = wav.createWriterFor (os, opts))
        w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

void writeSpectrogram (const juce::AudioBuffer<float>& b, double sr, const juce::File& f)
{
    const int N = b.getNumSamples();
    const int hop = 512, W = std::max (1, (N - 2048) / hop), H = 220;
    juce::Image img (juce::Image::RGB, W, H, true);
    juce::dsp::FFT fft (11);
    std::vector<float> buf (4096);
    for (int x = 0; x < W; ++x)
    {
        const int start = x * hop;
        std::fill (buf.begin(), buf.end(), 0.0f);
        for (int i = 0; i < 2048; ++i)
        {
            const float w = 0.5f - 0.5f * std::cos (2.0f * 3.14159265f * (float) i / 2047.0f);
            buf[(size_t) i] = 0.5f * (b.getSample (0, start + i) + b.getSample (1, start + i)) * w;
        }
        fft.performFrequencyOnlyForwardTransform (buf.data());
        for (int y = 0; y < H; ++y)
        {
            const double fhz = 30.0 * std::pow (2.0, (double) (H - 1 - y) / (double) H * 9.3);
            const int k = juce::jlimit (1, 1023, (int) (fhz * 2048.0 / sr));
            const float db = gainToDb (buf[(size_t) k] / 200.0f);
            const float t = clamp01 ((db + 90.0f) / 90.0f);
            img.setPixelAt (x, y, juce::Colour::fromHSV (0.7f - 0.7f * t, 0.8f, t, 1.0f));
        }
    }
    f.deleteFile();
    juce::PNGImageFormat png;
    if (auto os = f.createOutputStream())
        png.writeImageToStream (img, *os);
}

// A preset saved as XML (Preset::toTree layout). An LFO whose points read "lib:N" uses library shape N.
bool loadPresetXml (const juce::File& f, Preset& out)
{
    auto xml = juce::XmlDocument::parse (f);
    if (xml == nullptr) return false;
    const auto t = juce::ValueTree::fromXml (*xml);
    if (! t.isValid()) return false;
    out = Preset::fromTree (t);
    const auto lfos = t.getChildWithName ("LFOS");
    for (int i = 0; i < kNumLfos && i < lfos.getNumChildren(); ++i)
    {
        const auto pts = lfos.getChild (i).getProperty ("pts").toString();
        if (pts.startsWith ("lib:")) out.lfo[(size_t) i] = LfoShapes::library (pts.substring (4).getIntValue());
    }
    out.factory = true;
    return true;
}

juce::AudioBuffer<float> render (PlanetsProcessor& proc, const std::vector<Note>& notes, double seconds, double sr, float& cpu)
{
    const int total = (int) (seconds * sr);
    juce::AudioBuffer<float> out (2, total);
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    proc.setPlayHead (&renderHead);
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    for (int pos = 0; pos < total; pos += 512)
    {
        const int n = std::min (512, total - pos);
        renderHead.ppq = (double) pos / sr * renderHead.bpm / 60.0;
        buf.setSize (2, n, false, false, true);
        midi.clear();
        for (auto& nt : notes)
        {
            const int on = (int) (nt.start * sr), off = (int) ((nt.start + nt.len) * sr);
            if (on >= pos && on < pos + n) midi.addEvent (juce::MidiMessage::noteOn (1, nt.note, nt.vel), on - pos);
            if (off >= pos && off < pos + n) midi.addEvent (juce::MidiMessage::noteOff (1, nt.note), off - pos);
        }
        proc.processBlock (buf, midi);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, buf, c, 0, n);
    }
    const auto t1 = juce::Time::getMillisecondCounterHiRes();
    cpu = (float) ((t1 - t0) / 1000.0 / seconds);
    return out;
}
}

#if __has_include("DevTools.h")
 #include "DevTools.h"      // local helpers, not part of the project
#endif

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::StringArray args;
    for (int i = 1; i < argc; ++i) args.add (argv[i]);
    const juce::String cmd = args.isEmpty() ? "analyze" : args[0];
    const double sr = 48000.0;

   #if __has_include("DevTools.h")
    if (const int code = devTools (cmd, args); code >= 0) return code;
   #endif

    auto proc = std::make_unique<PlanetsProcessor>();
    proc->setPlayConfigDetails (0, 2, sr, 512);
    proc->prepareToPlay (sr, 512);
    const auto& factoryPresets = PresetLibrary::factory();
    // "analyze|wav <dir> <file.xml|folder of xml>" works on presets saved as XML instead of the factory list
    std::vector<Preset> xmlPresets;
    if ((cmd == "analyze" || cmd == "wav") && args.size() > 2 && (args[2].endsWith (".xml") || juce::File (args[2]).isDirectory()))
    {
        juce::Array<juce::File> files;
        const juce::File src (args[2]);
        if (src.isDirectory()) files = src.findChildFiles (juce::File::findFiles, false, "*.xml");
        else files.add (src);
        files.sort();
        for (auto& f : files)
        {
            Preset p;
            if (loadPresetXml (f, p)) xmlPresets.push_back (p);
            else std::fprintf (stderr, "could not read %s\n", f.getFullPathName().toRawUTF8());
        }
        args.set (2, {});
    }
    const auto& presets = xmlPresets.empty() ? factoryPresets : xmlPresets;

    if (cmd == "drop-test" && args.size() > 1)
    {
        // Exercise the actual editor hit targets at host scale, including child controls.
        const juce::StringArray files { juce::File::getCurrentWorkingDirectory().getChildFile (args[1]).getFullPathName() };
        proc->uiScale = 1.25f;
        proc->lastTab = 6;
        proc->cosmosView = false;
        PlanetsEditor editor (*proc);
        editor.setVisible (true);
        editor.advanceForScreenshot();
        auto targetAt = [&] (int x, int y) -> juce::FileDragAndDropTarget*
        {
            for (auto* c = editor.getComponentAt (x*5/4, y*5/4); c != nullptr; c = c->getParentComponent())
                if (auto* target = dynamic_cast<juce::FileDragAndDropTarget*> (c))
                    if (target->isInterestedInFileDrag (files)) return target;
            return nullptr;
        };
        auto waitFor = [] (auto ready)
        {
            for (int i = 0; i < 3000 && ! ready(); ++i)
            {
                juce::Thread::sleep (10);
                juce::Timer::callPendingTimersSynchronously();
            }
            return ready();
        };
        auto* labPage = dynamic_cast<LabPage*> (targetAt (800,300));
        if (labPage == nullptr || labPage != targetAt (250,570) || labPage != targetAt (80,480)) return 1;
        if (labPage->isInterestedInFileDrag ({}) || labPage->isInterestedInFileDrag ({ files[0] + ".mid" })
            || ! labPage->isInterestedInFileDrag ({ files[0], files[0] })) return 2;
        auto& lab = proc->lab;
        labPage->fileDragEnter (files,800,300);
        labPage->fileDragExit (files);
        if (lab.busy()) return 3;
        labPage->filesDropped (files,250,510);
        if (! lab.listBusy() || ! labPage->isInterestedInFileDrag (files)) return 4;
        if (! waitFor ([&] { labPage->refresh(); return ! lab.busy(); })) return 5;
        if (lab.results.size() != 4 || proc->currentPresetName != "Init") return 6;
        std::puts ("Lab matched four sounds without loading a preset");

        // several sounds at once fill the morph slots, one after another, and a fifth is refused
        labPage->filesDropped ({ files[0], files[0], files[0] },800,300);
        if (lab.slot (0).waiting.isEmpty() || lab.slot (2).waiting.isEmpty() || lab.results.size() != 4) return 13;
        labPage->filesDropped (files,100,194+38*3+10);
        if (lab.slot (3).waiting.isEmpty()) return 14;
        labPage->filesDropped ({ files[0], files[0] },800,300);
        if (! waitFor ([&] { labPage->refresh(); return ! lab.busy(); })) return 15;
        if (lab.filledSlots().size() != 4 || proc->currentPresetName != "Init") return 16;
        std::puts ("Four dropped sounds are ready to morph");

        // capture a sound, move away, and come back to it by clicking its slot
        const auto src = juce::Desktop::getInstance().getMainMouseSource();
        auto click = [&] (juce::Point<float> at)
        {
            labPage->mouseDown (juce::MouseEvent (src, at, {}, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, labPage, labPage, juce::Time::getCurrentTime(),
                                                  at, juce::Time::getCurrentTime(), 1, false));
        };
        auto press = [&] (const juce::String& name, int number)
        {
            for (auto* c : labPage->getChildren())
                if (auto* b = dynamic_cast<juce::TextButton*> (c); b != nullptr && b->getButtonText() == name && number-- == 0) { b->onClick(); return true; }
            return false;
        };
        const juce::Point<float> slotA (100, 204), slotB (100, 242);
        proc->applyPreset (factoryPresets[4]);
        if (! press ("Capture", 0)) return 17;
        const auto captured = proc->captureState ("x", "Keys").values;
        proc->applyPreset (factoryPresets[9]);
        if (! press ("Capture", 1)) return 18;
        editor.showScreenshotView (0);          // leaving the page and coming back must not touch the slots
        proc->applyPreset (factoryPresets[12]);
        editor.showScreenshotView (6);
        if (lab.slot (0).sound.name != factoryPresets[4].name || lab.slot (1).sound.name != factoryPresets[9].name) return 19;
        click (slotA);
        if (proc->currentPresetName != factoryPresets[4].name || proc->captureState ("x", "Keys").values != captured) return 20;
        click (slotB);
        if (proc->currentPresetName != factoryPresets[9].name) return 21;
        click (slotA);
        if (proc->currentPresetName != factoryPresets[4].name) return 22;
        std::puts ("Captured sounds come back when their slot is clicked");
        lab.mix = 1.0f / 6;
        if (lab.blend().name != factoryPresets[4].name + " + " + factoryPresets[9].name || lab.mixLabel() != "A 50  B 50") return 23;

        // the slots are saved with the project and can be cleared one by one
        juce::MemoryBlock state;
        proc->getStateInformation (state);
        for (int i = 0; i < 4; ++i) lab.clearSlot (i);
        if (! lab.filledSlots().empty()) return 24;
        proc->setStateInformation (state.getData(), (int) state.getSize());
        if (lab.filledSlots().size() != 4 || lab.slot (1).sound.name != factoryPresets[9].name) return 25;
        lab.clearSlot (1);
        if (lab.filledSlots() != std::vector<int> { 0, 2, 3 }) return 26;
        lab.match (juce::File (files[0]), proc->captureState ("x", "Keys"));
        lab.clearResults();
        if (lab.listBusy() || lab.source.isNotEmpty() || ! waitFor ([&] { lab.poll(); return ! lab.busy(); }) || ! lab.results.empty()) return 27;
        std::puts ("Slots and results clear and survive saving");
        // full screen fills the plugin window and nothing more, and Escape leaves it
        editor.showScreenshotView (7);
        std::function<juce::TextButton* (juce::Component&, const juce::String&)> named = [&] (juce::Component& c, const juce::String& text) -> juce::TextButton*
        {
            if (auto* b = dynamic_cast<juce::TextButton*> (&c); b != nullptr && b->getButtonText() == text) return b;
            for (auto* child : c.getChildren())
                if (auto* found = named (*child, text)) return found;
            return nullptr;
        };
        auto* expand = named (editor, "Full screen");
        if (expand == nullptr || expand->onClick == nullptr) return 30;
        const int windows = juce::Desktop::getInstance().getNumComponents();
        expand->onClick();
        auto* main = expand->getParentComponent()->getParentComponent();
        juce::Component* cover = nullptr;       // the topmost visible child has to be the full screen view
        for (auto* child : main->getChildren()) if (child->isVisible()) cover = child;
        if (cover == nullptr || cover->getBounds() != main->getLocalBounds() || juce::Desktop::getInstance().getNumComponents() != windows) return 31;
        if (! cover->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)) || cover->isVisible()) return 32;
        std::printf ("Full screen covers the plugin window (%d x %d) and closes\n", cover->getWidth(), cover->getHeight());
        proc->initSound();
        editor.showScreenshotView (0);
        for (int mode : { engAnalog, engGranular, engSample, engWavetable, engSpectral })
        {
            auto* param = proc->apvts.getParameter ("oscA_engine");
            param->setValueNotifyingHost (param->convertTo0to1 ((float) mode));
            editor.advanceForScreenshot();
            auto* display = targetAt (570,200);
            if (mode == engAnalog) { if (display != nullptr) return 7; continue; }
            if (display == nullptr) return 8;
            if (mode == engSample) proc->apvts.getParameter ("oscA_gr_src")->setValueNotifyingHost (1.0f);
            display->fileDragEnter (files,100,80);
            display->filesDropped (files,100,80);
            if (mode == engGranular)
            {
                if (! waitFor ([&] { return proc->engine.getUserSample (0) != nullptr; })) return 9;
                if (proc->engine.getUserSamplePath (0) != files[0] || proc->engine.getUserSample (1) != nullptr
                    || proc->apvts.getRawParameterValue ("oscA_gr_src")->load() != 0) return 10;
                std::puts ("Granular loaded the sample into oscillator A");
            }
            else if (mode == engSample)
            {
                if (! waitFor ([&] { return proc->apvts.getRawParameterValue ("oscA_gr_src")->load() == 0; })) return 28;
                if (proc->engine.getUserSamplePath (0) != files[0]) return 29;
                std::puts ("Sample drop passed");
            }
            else
            {
                if (! waitFor ([&] { return proc->engine.imports.status[0].load() != 1; })) return 11;
                if (! proc->engine.imports.get (0) || proc->engine.imports.pathFor (0) != files[0]
                    || (int) proc->apvts.getRawParameterValue ("oscA_table")->load() != WavetableBank::firstUser()) return 12;
                std::puts (mode == engWavetable ? "Wavetable drop passed" : "Spectral drop passed");
                proc->engine.imports.load (0, {}, false);
            }
        }
        return 0;
    }

    if (cmd == "lab-test" && args.size() > 1)
    {
        const auto& registry = ParamRegistry::get();
        for (int i = 0; i < registry.size(); ++i)
            for (int j = 0; j < i; ++j)
                if (registry.def (i).name == registry.def (j).name)
                {
                    std::printf ("Duplicate host parameter: %s\n", registry.def (i).name.toRawUTF8());
                    return 8;
                }
        lab::Search job;
        job.anchor = presets[58];
        Rng first (10), second (10);
        auto a = lab::mutate (job.anchor,.5f,first);
        auto b = lab::mutate (job.anchor,.5f,second);
        if (a.values != b.values || a.values == job.anchor.values) return 1;
        if (lab::morph (a,job.anchor,1).values != job.anchor.values) return 2;
        for (auto id : { "master","oscA_level","oscA_engine","oscA_oct","oscA_semi","oscA_on" })
            if (a.get (id,-1) != job.anchor.get (id,-1)) return 3;
        job.run();
        if (job.results.size() != 6) return 4;
        lab::Search match;
        match.anchor = job.anchor; match.file = juce::File (args[1]);
        match.run();
        if (match.results.size() != 4 || match.progress < .99f) return 5;
        float previous = 0;
        for (auto& result : match.results)
        {
            std::printf ("%s %.4f %s\n", result.patch.name.toRawUTF8(), result.loss, result.patch.description.toRawUTF8());
            if (! std::isfinite (result.loss) || result.loss < previous || result.loss >= 100) return 6;
            previous = result.loss;
        }
        lab::Search cancelled;
        cancelled.file = match.file;
        std::thread background ([&] { cancelled.run(); });
        while (! cancelled.done && cancelled.progress < .02f) juce::Thread::sleep (1);
        cancelled.cancel = true;
        background.join();
        if (! cancelled.results.empty() || ! cancelled.done) return 7;
        return 0;
    }
    if (cmd == "import-test" && args.size() > 1)
    {
        auto& bank = proc->engine.imports;
        bank.load (0, args[1], false);
        if (! bank.get (0)) return 1;
        const int frames = bank.get (0)->numFrames;
        std::printf ("%d frames, reference %.2f Hz\n", frames, bank.get (0)->source.refHz);
        if (args.size() > 2 && frames != args[2].getIntValue()) return 2;
        juce::MemoryBlock state;
        proc->getStateInformation (state);
        bank.load (0, {}, false);
        proc->setStateInformation (state.getData(), (int) state.getSize());
        for (int i = 0; i < 1000 && bank.status[0].load() == 1; ++i) juce::Thread::sleep (10);
        if (! bank.get (0) || bank.get (0)->numFrames != frames) return 3;
        for (int mode : { engWavetable, engSpectral })
        {
            auto patch = proc->captureState ("Import", "Keys");
            patch.set ("oscA_table", (float) WavetableBank::firstUser());
            patch.set ("oscA_engine", (float) mode);
            HeadlessSynth synth;
            synth.load (Preset::fromTree (patch.toTree()));
            juce::AudioBuffer<float> audio;
            synth.renderNote (audio, 60, .8f, .4, .6);
            const auto peak = audio.getMagnitude (0, audio.getNumSamples());
            if (! std::isfinite (peak) || peak < .001f) return 4;
        }
        return 0;
    }
    if (cmd == "params")
    {
        const auto& reg = planets::ParamRegistry::get();
        for (int i = 0; i < reg.size(); ++i)
        {
            const auto& d = reg.def (i);
            std::printf ("%-22s %-7s %10.4g %10.4g def %-8.4g skew %.3g %s %s\n", d.id.toRawUTF8(),
                         d.kind == planets::PKind::Float ? "float" : d.kind == planets::PKind::Choice ? "choice" : d.kind == planets::PKind::Bool ? "bool" : "int",
                         d.minV, d.maxV, d.defV, d.skew, d.modulatable ? "M" : "-", d.choices.joinIntoString ("|").toRawUTF8());
        }
        return 0;
    }

    if (cmd == "list")
    {
        for (size_t i = 0; i < presets.size(); ++i)
            std::printf ("%3d  %-28s %-10s planet %d\n", (int) i, presets[i].name.toRawUTF8(), presets[i].category.toRawUTF8(), presets[i].planet);
        return 0;
    }

    if (cmd == "analyze" || cmd == "wav")
    {
        const juce::File outDir (args.size() > 1 ? args[1] : "render-out");
        outDir.createDirectory();
        const bool writeFiles = cmd == "wav";
        const juce::String only = args.size() > 2 ? args[2] : juce::String();
        std::printf ("%-4s %-28s %-8s %7s %7s %7s %6s %6s %6s %5s %6s %6s %s\n", "idx", "name", "cat", "peak", "rms", "loud", "cent", "lvl", "corr", "cpu", "dc", "tail", "flags");
        float worstCpu = 0;
        for (size_t i = 0; i < presets.size(); ++i)
        {
            const auto& p = presets[i];
            if (only.startsWithChar ('#')) { if (only.substring (1).getIntValue() != (int) i) continue; }
            else if (only.isNotEmpty() && ! p.name.containsIgnoreCase (only) && juce::String ((int) i) != only) continue;
            proc->applyPreset (p);
            proc->reset();
            proc->prepareToPlay (sr, 512);
            const auto notes = phraseFor (p.category);
            double heldEnd = 0;
            for (auto& n : notes) heldEnd = std::max (heldEnd, n.start + n.len);
            float cpu = 0;
            const auto audio = render (*proc, notes, heldEnd + 2.5, sr, cpu);
            const auto s = analyse (audio, sr, heldEnd);
            worstCpu = std::max (worstCpu, cpu);
            juce::String flags;
            if (s.bad) flags << "NAN ";
            if (s.peakDb > -0.3f) flags << "HOT ";
            if (s.rmsDb < -30.0f) flags << "QUIET ";
            if (std::abs (s.dc) > 0.01f) flags << "DC ";
            if (s.centroidStd < 0.05f && s.levelStd < 0.8f) flags << "STATIC ";
            if (s.tailDb > s.loudDb - 3.0f) flags << "RUNAWAY ";
            std::printf ("%-4d %-28s %-8s %7.1f %7.1f %7.1f %6.2f %6.2f %6.2f %5.3f %6.3f %6.1f %s\n", (int) i, p.name.toRawUTF8(), p.category.toRawUTF8(),
                         s.peakDb, s.rmsDb, s.loudDb, s.centroidStd, s.levelStd, s.corr, cpu, s.dc, s.tailDb, flags.toRawUTF8());
            std::fflush (stdout);
            if (writeFiles)
            {
                const auto base = juce::File::createLegalFileName (juce::String ((int) i).paddedLeft ('0', 3) + "_" + p.name);
                writeWav (audio, sr, outDir.getChildFile (base + ".wav"));
                writeSpectrogram (audio, sr, outDir.getChildFile (base + ".png"));
            }
        }
        std::printf ("worst realtime factor: %.3f\n", worstCpu);
        return 0;
    }

    if (cmd == "knobs")
    {
        // contact sheet of knob finishes: knobs <out.png> [theme,theme,...]
        const juce::File out (args.size() > 1 ? args[1] : "knobs.png");
        juce::Array<int> ids { 1, 18, 6, 12, 10, 2, 3, 19 };
        if (args.size() > 2) { ids.clear(); for (auto& t : juce::StringArray::fromTokens (args[2], ",", "")) ids.add (t.getIntValue()); }
        const float scale = 2.0f;
        const int W = 900, rowH = 110;
        const int H = rowH * ids.size();
        juce::Image img (juce::Image::ARGB, (int) (W * scale), (int) (H * scale), true);
        {
            juce::Graphics g (img);
            g.addTransform (juce::AffineTransform::scale (scale));
            for (int row = 0; row < ids.size(); ++row)
            {
                const auto& t = themeAt (ids[row]);
                const auto look = KnobLook::fromTheme (t);
                juce::Rectangle<float> band (0.0f, (float) (row * rowH), (float) W, (float) rowH);
                g.setColour (t.panel);
                g.fillRect (band);
                g.setColour (t.text);
                g.setFont (Fonts::ui (15.0f));
                g.drawText (t.name, band.removeFromLeft (150.0f).reduced (14.0f, 0.0f), juce::Justification::centredLeft);
                const float sizes[] = { 64, 52, 44, 36, 30, 24 };
                float x = 170.0f;
                int k = 0;
                for (float d : sizes)
                {
                    const float angle = juce::jmap ((float) ((k * 37) % 100) / 100.0f, -2.35f, 2.35f);
                    KnobRenderer::draw (g, { x, band.getCentreY() - d * 0.5f, d, d }, angle, look, t.pointer);
                    x += d + 46.0f;
                    ++k;
                }
            }
        }
        juce::PNGImageFormat png;
        out.deleteFile();
        juce::FileOutputStream os (out);
        png.writeImageToStream (img, os);
        std::printf ("wrote %s\n", out.getFullPathName().toRawUTF8());
        return 0;
    }

    if (cmd == "headless")
    {
        // renders a preset through HeadlessSynth (background engine) and reports level + speed
        const int idx = juce::jlimit (0, (int) presets.size() - 1, args.size() > 1 ? args[1].getIntValue() : 0);
        HeadlessSynth hs;
        hs.prepare (sr);
        hs.load (presets[(size_t) idx]);
        juce::AudioBuffer<float> a;
        const double t0 = juce::Time::getMillisecondCounterHiRes();
        hs.renderNote (a, 60, 0.8f, 1.5, 3.0);
        const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
        double e = 0;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < a.getNumSamples(); ++i) e += (double) a.getSample (c, i) * a.getSample (c, i);
        std::printf ("%s: rms %.1f dB, peak %.1f dB, rendered 3 s in %.0f ms\n", presets[(size_t) idx].name.toRawUTF8(),
                     gainToDb ((float) std::sqrt (e / (2.0 * a.getNumSamples()))), gainToDb (a.getMagnitude (0, a.getNumSamples())), ms);
        return 0;
    }

    if (cmd == "packs")
    {
        // how long the installed packs take: read once, read again, and switching to each of their sounds
        if (args.size() > 1 && args[1] == "time")
        {
            auto t0 = juce::Time::getMillisecondCounterHiRes();
            const auto all = PresetLibrary::loadPacks (PresetLibrary::packFolder());
            const auto t1 = juce::Time::getMillisecondCounterHiRes();
            PresetLibrary::loadPacks (PresetLibrary::packFolder());
            const auto t2 = juce::Time::getMillisecondCounterHiRes();
            std::printf ("%d sounds: first read %.0f ms, again %.1f ms\n", (int) all.size(), t1 - t0, t2 - t1);
            std::vector<std::pair<double, juce::String>> times;
            for (size_t i = 0; i < all.size(); i += (size_t) juce::jmax (1, args[2].getIntValue()))
            {
                t0 = juce::Time::getMillisecondCounterHiRes();
                proc->applyPreset (all[i]);
                times.push_back ({ juce::Time::getMillisecondCounterHiRes() - t0, all[i].pack + ":" + all[i].name });
                for (int o = 0; o < kNumOsc; ++o)
                    if (all[i].samplePaths[(size_t) o].isNotEmpty() && proc->engine.getUserSample (o) == nullptr)
                        std::printf ("sample not loaded: %s\n", (all[i].name + " " + all[i].samplePaths[(size_t) o]).toRawUTF8());
                for (int wait = 0; wait < 4000; wait += 5)
                {
                    bool loading = false;
                    for (auto& s : proc->engine.imports.status) loading = loading || s.load() == 1;
                    if (! loading) break;
                    juce::Thread::sleep (5);
                }
                for (int k = 0; k < 8; ++k)
                    if (all[i].tablePaths[(size_t) k].isNotEmpty() && proc->engine.imports.status[k].load() < 0)
                        std::printf ("table not loaded: %s\n", (all[i].name + " " + all[i].tablePaths[(size_t) k]).toRawUTF8());
            }
            // "packs time <step> load": a three-note chord with every sound, as a share of real time
            std::vector<std::pair<float, juce::String>> loads;
            for (size_t i = 0; args.contains ("load") && i < all.size(); i += (size_t) juce::jmax (1, args[2].getIntValue()))
            {
                proc->applyPreset (all[i]);
                proc->reset();
                float cpu = 0;
                const auto audio = render (*proc, { { 0.0, 1.5, 48, 0.8f }, { 0.0, 1.5, 55, 0.8f }, { 0.0, 1.5, 63, 0.8f } }, 2.0, sr, cpu);
                const auto s = analyse (audio, sr, 1.5);
                if (s.bad || s.peakDb > 6.0f) std::printf ("check: %s peak %.1f dB%s\n", all[i].name.toRawUTF8(), s.peakDb, s.bad ? " BAD NUMBERS" : "");
                loads.push_back ({ cpu, all[i].pack + ":" + all[i].name });
            }
            std::sort (loads.rbegin(), loads.rend());
            if (! loads.empty()) std::printf ("load: median %.3f\n", loads[loads.size() / 2].first);
            for (size_t i = 0; i < juce::jmin ((size_t) 12, loads.size()); ++i) std::printf ("  %.3f  %s\n", loads[i].first, loads[i].second.toRawUTF8());
            std::sort (times.rbegin(), times.rend());
            std::printf ("switching: median %.1f ms\n", times[times.size() / 2].first);
            for (size_t i = 0; i < juce::jmin ((size_t) 8, times.size()); ++i) std::printf ("  %.0f ms  %s\n", times[i].first, times[i].second.toRawUTF8());
            return 0;
        }
        const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory)
                             .getChildFile ("Planets-" + juce::Uuid().toString());
        std::vector<const Preset*> chosen;
        for (const auto& p : factoryPresets) chosen.push_back (&p);
        if (PresetLibrary::createPack (dir, "Library", chosen).failed()
            || PresetLibrary::createPack (dir, "Library", chosen).wasOk()
            || PresetLibrary::createPack (dir, "../Escape", chosen).wasOk()
            || PresetLibrary::createPack (dir, "Empty", {}).wasOk()) return 31;
        const auto restored = PresetLibrary::loadPacks (dir);
        if (restored.size() != chosen.size()) return 32;
        for (size_t i = 0; i < restored.size(); ++i)
        {
            const auto& p = restored[i];
            if (p.editable() || p.name != chosen[i]->name || p.category != chosen[i]->category
                || p.planet != chosen[i]->planet || resolvePresetValues (p) != resolvePresetValues (*chosen[i])
                || PresetLibrary::keyFor (p) == PresetLibrary::keyFor (*chosen[i])
                || PresetLibrary::deleteUserPreset (p)) return 33;
        }
        dir.getChildFile ("Library.planetspack").deleteFile();
        dir.deleteFile();
        std::printf ("Round trip passed for %d presets\n", (int) restored.size());
        return 0;
    }

    if (cmd == "preview")
    {
        std::setvbuf (stdout, nullptr, _IONBF, 0);
        // preset browser audition: render every preview clip, then run the player through the processor
        const int n = juce::jlimit (1, (int) presets.size(), args.size() > 1 ? args[1].getIntValue() : (int) presets.size());
        HeadlessSynth hs;
        double worstMs = 0.0, totalMs = 0.0;
        int bad = 0;
        for (int i = 0; i < n; ++i)
        {
            juce::AudioBuffer<float> clip;
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            PreviewPlayer::renderClip (hs, presets[(size_t) i], sr, clip);
            const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
            worstMs = std::max (worstMs, ms);
            totalMs += ms;
            const float rms = gainToDb (std::max (clip.getRMSLevel (0, 0, clip.getNumSamples()), clip.getRMSLevel (1, 0, clip.getNumSamples())));
            const bool quiet = rms < -45.0f;
            bad += quiet ? 1 : 0;
            std::printf ("%3d %-28s %-9s %5.2f s  rms %6.1f dB  %5.1f ms%s\n", i, presets[(size_t) i].name.toRawUTF8(),
                         presets[(size_t) i].category.toRawUTF8(), clip.getNumSamples() / sr, rms, ms, quiet ? "  QUIET" : "");
        }
        std::printf ("clips: %d rendered, mean %.1f ms, worst %.1f ms, %d quiet\n", n, totalMs / n, worstMs, bad);

        // the player, mixed by the processor after the engine (no notes played, so only the preview sounds)
        auto& pv = proc->preview;
        pv.setEnabled (true);
        pv.setGainDb (-6.0f);
        juce::MidiBuffer midi;
        juce::AudioBuffer<float> block (2, 512);
        std::vector<float> outL;
        auto run = [&] (double seconds)
        {
            const int blocks = (int) std::ceil (seconds * sr / 512.0);
            for (int b = 0; b < blocks; ++b)
            {
                midi.clear();
                block.clear();
                proc->processBlock (block, midi);
                pv.pump();
                for (int i = 0; i < 512; ++i) outL.push_back (block.getSample (0, i));
            }
        };
        auto waitFor = [&] (const Preset& p)
        {
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            while (! pv.isCached (p) && juce::Time::getMillisecondCounterHiRes() - t0 < 5000.0)
            {
                juce::Thread::sleep (2);
                pv.pump();
            }
            pv.pump();
            return juce::Time::getMillisecondCounterHiRes() - t0;
        };
        auto rmsDb = [&] (size_t from, size_t to)
        {
            double e = 0.0;
            for (size_t i = from; i < to && i < outL.size(); ++i) e += (double) outL[i] * outL[i];
            return gainToDb ((float) std::sqrt (e / (double) std::max<size_t> (1, to - from)));
        };
        auto maxStep = [&] (size_t from, size_t to)
        {
            float m = 0.0f;
            for (size_t i = std::max<size_t> (1, from); i < to && i < outL.size(); ++i) m = std::max (m, std::abs (outL[i] - outL[i - 1]));
            return m;
        };

        const auto& a = presets[0];
        const auto& b = presets[(size_t) std::min (1, (int) presets.size() - 1)];
        pv.play (a);
        const double waitA = waitFor (a);
        const size_t aStart = outL.size();
        run (1.0);
        const size_t bStart = outL.size();
        pv.play (b);
        const double waitB = waitFor (b);
        run (1.0);
        const size_t stopAt = outL.size();
        pv.stop();
        run (0.4);
        const size_t end = outL.size();
        bool finite = true;
        for (auto v : outL) finite = finite && std::isfinite (v);
        std::printf ("player: %s ready after %.0f ms, rms %.1f dB | crossfade to %s after %.0f ms, rms %.1f dB, "
                     "largest step %.3f (vs %.3f while steady) | after stop: rms %.1f dB, sounding %d | cached %d, retiring %d, finite %d\n",
                     a.name.toRawUTF8(), waitA, rmsDb (aStart, bStart), b.name.toRawUTF8(), waitB, rmsDb (bStart, stopAt),
                     maxStep (bStart, bStart + 9600), maxStep (aStart + 4800, aStart + 24000), rmsDb (end - 4800, end),
                     pv.isSounding() ? 1 : 0, pv.numCached(), pv.numRetiring(), finite ? 1 : 0);
        bool ok = finite && rmsDb (aStart, bStart) > -45.0f && rmsDb (end - 4800, end) < -90.0f && ! pv.isSounding();

        // the browser's hover logic: rest on the first row, then leave the list
        {
            PresetBrowser br (*proc);
            br.setBounds (0, 0, 1280, 668);
            br.setVisible (true);
            for (int k = 0; k < 40; ++k) br.refresh();   // draw the planet thumbnails first: they are slow once
            auto* rowComp = br.getComponentAt (400, 165);
            const auto src = juce::Desktop::getInstance().getMainMouseSource();
            auto ev = [&] (juce::Component* c)
            {
                return juce::MouseEvent (src, { 400.0f, 10.0f }, {}, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, c, c,
                                         juce::Time::getCurrentTime(), { 400.0f, 10.0f }, juce::Time::getCurrentTime(), 0, false);
            };
            bool early = false, wanted = false, released = false;
            if (rowComp != nullptr && rowComp != &br)
            {
                rowComp->mouseEnter (ev (rowComp));
                const double t0 = juce::Time::getMillisecondCounterHiRes();
                while (juce::Time::getMillisecondCounterHiRes() - t0 < 400.0)
                {
                    br.refresh();
                    pv.pump();
                    const double dt = juce::Time::getMillisecondCounterHiRes() - t0;
                    if (dt < 100.0 && pv.isWanted (presets[0])) early = true;
                    if (dt > 250.0 && pv.isWanted (presets[0])) wanted = true;
                    juce::Thread::sleep (10);
                }
                rowComp->mouseExit (ev (rowComp));
                juce::Thread::sleep (160);
                br.refresh();
                released = ! pv.isWanted (presets[0]);
            }
            std::printf ("browser: %d presets shown, row found %d, silent while passing %d, plays after resting %d, stops after leaving %d\n",
                         br.numShown(), rowComp != nullptr && rowComp != &br ? 1 : 0, early ? 0 : 1, wanted ? 1 : 0, released ? 1 : 0);
            ok = ok && ! early && wanted && released;
        }

        // your own presets: save, find, rename (the star follows), delete; favorites kept in a scratch file
        {
            FavoritesStore fav;
            const auto favFile = juce::File::createTempFile ("favorites.xml");
            fav.setFile (favFile);
            auto mine = proc->captureState ("zz Browser Check", "Leads");
            juce::String err;
            const bool saved = PresetLibrary::saveUserPreset (mine, err);
            auto findMine = [] (const juce::String& name)
            {
                for (auto& u : PresetLibrary::loadUserPresets())
                    if (u.name == name) return u;
                return Preset {};
            };
            auto found = findMine ("zz Browser Check");
            const bool foundOk = found.file.existsAsFile() && found.category == "Leads";
            fav.setFavorite (PresetLibrary::keyFor (found), true);
            const auto oldKey = PresetLibrary::keyFor (found);
            const bool renamed = PresetLibrary::renameUserPreset (found, "zz Browser Check 2", err);
            fav.rename (oldKey, PresetLibrary::keyFor (found));
            FavoritesStore reread;
            reread.setFile (favFile);
            const bool starMoved = reread.isFavorite (PresetLibrary::keyFor (found)) && ! reread.isFavorite (oldKey);
            const bool renamedOnDisk = findMine ("zz Browser Check 2").file.existsAsFile() && ! findMine ("zz Browser Check").file.existsAsFile();
            const bool deleted = PresetLibrary::deleteUserPreset (found) && ! findMine ("zz Browser Check 2").file.existsAsFile();
            favFile.deleteFile();
            std::printf ("user presets: saved %d, found %d, renamed %d (on disk %d, star moved %d), deleted %d%s\n", saved ? 1 : 0,
                         foundOk ? 1 : 0, renamed ? 1 : 0, renamedOnDisk ? 1 : 0, starMoved ? 1 : 0, deleted ? 1 : 0,
                         err.isNotEmpty() ? (" (" + err + ")").toRawUTF8() : "");
            ok = ok && saved && foundOk && renamed && renamedOnDisk && starMoved && deleted;
        }
        std::printf ("%s\n", ok ? "PREVIEW OK" : "PREVIEW FAILED");

        // optional: pictures of the browser's other states (favorites, your presets, saving, no results)
        if (args.size() > 2)
        {
            const juce::File outDir (args[2]);
            outDir.createDirectory();
            PresetBrowser br (*proc);
            br.setBounds (0, 0, 1280, 668);
            br.setVisible (true);
            for (int k = 0; k < 40; ++k) br.refresh();
            auto snap = [&] (const juce::String& name)
            {
                const auto f = outDir.getChildFile (name + ".png");
                f.deleteFile();
                juce::PNGImageFormat png;
                if (auto os = f.createOutputStream()) png.writeImageToStream (br.createComponentSnapshot (br.getLocalBounds()), *os);
                std::printf ("wrote %s\n", f.getFullPathName().toRawUTF8());
            };
            for (auto& pack : PresetLibrary::packs (PresetLibrary::packFolder()))
            {
                br.setBank (PresetBrowser::Bank::pack, pack->name);
                snap ("browser_" + pack->label().replaceCharacter (' ', '_'));
            }
            br.setBank (PresetBrowser::Bank::all);
            snap ("browser_all");
            br.setBank (PresetBrowser::Bank::favorites);
            snap ("browser_favorites");
            br.setBank (PresetBrowser::Bank::user);
            snap ("browser_user");
            for (auto* c : br.getChildren())
                if (auto* btn = dynamic_cast<juce::TextButton*> (c))
                    if (btn->isVisible() && btn->getButtonText() == "Save" && btn->onClick != nullptr) { btn->onClick(); break; }
            snap ("browser_saving");
            br.setTab (PresetBrowser::tabAll);
            for (auto* c : br.getChildren())
                if (auto* ed = dynamic_cast<juce::TextEditor*> (c))
                    if (ed->isVisible() && ed->getTextToShowWhenEmpty().startsWith ("Search")) { ed->setText ("xyzzy nothing", false); if (ed->onTextChange) ed->onTextChange(); break; }
            snap ("browser_nothing");
        }
        // This command creates a browser without an editor to release its UI caches.
        releaseBrowserCaches();
        KnobRenderer::releaseCache();
        releaseGrain();
        Fonts::releaseFaces();
        return ok ? 0 : 1;
    }

    if (cmd == "modalscan")
    {
        // loudness of one Modal note for every material and exciter: modalscan [note] [pos] [hard]
        const int nn = args.size() > 1 ? args[1].getIntValue() : 60;
        const float pos = args.size() > 2 ? (float) args[2].getDoubleValue() : 0.3f;
        const float hard = args.size() > 3 ? (float) args[3].getDoubleValue() : 0.5f;
        const auto& mats = PhysicalChoices::materials();
        const auto& excs = PhysicalChoices::exciters();
        std::printf ("%-10s", "peak dB");
        for (auto& e : excs) std::printf (" %8s", e.substring (0, 8).toRawUTF8());
        std::printf ("\n");
        for (int m = 0; m < mats.size(); ++m)
        {
            std::printf ("%-10s", mats[m].toRawUTF8());
            for (int e = 0; e < excs.size(); ++e)
            {
                Preset p;
                p.set ("oscA_engine", (float) engModal);
                p.set ("oscA_md_material", (float) m);
                p.set ("oscA_md_exciter", (float) e);
                p.set ("oscA_md_pos", pos);
                p.set ("oscA_md_hard", hard);
                p.set ("oscA_mod_src", 5.0f);
                p.set ("noise_on", 1.0f);
                p.set ("noise_level", 0.0f);
                p.set ("env1_attack", 0.0f); p.set ("env1_sustain", 1.0f); p.set ("env1_release", 0.3f);
                p.set ("limiter", 0.0f);
                p.set ("master", 0.0f);
                proc->applyPreset (p);
                proc->reset();
                proc->prepareToPlay (sr, 512);
                float cpu = 0;
                const auto a = render (*proc, { { 0.0, 1.0, nn, 0.8f } }, 1.4, sr, cpu);
                std::printf (" %8.1f", gainToDb (a.getMagnitude (0, a.getNumSamples())));
            }
            std::printf ("\n");
        }
        return 0;
    }

    if (cmd == "bench")
    {
        // dense worst case: 8-note chord on the heaviest preset settings
        const int idx = args.size() > 1 ? args[1].getIntValue() : 0;
        proc->applyPreset (presets[(size_t) juce::jlimit (0, (int) presets.size() - 1, idx)]);
        std::vector<Note> notes;
        for (int k = 0; k < 8; ++k) notes.push_back ({ 0.0, 9.0, 48 + k * 3, 0.8f });
        float cpu = 0;
        render (*proc, notes, 10.0, sr, cpu);
        std::printf ("8 voices: realtime factor %.4f (%.1f%% of one core)\n", cpu, cpu * 100.0f);
        return 0;
    }

    if (cmd == "shot")
    {
        const juce::File outDir (args.size() > 1 ? args[1] : "shots");
        outDir.createDirectory();
        const int presetIdx = args.size() > 2 ? args[2].getIntValue() : 1;
        const float shotScale = args.size() > 4 ? (float) args[4].getDoubleValue() : 1.0f;
        proc->applyPreset (presets[(size_t) juce::jlimit (0, (int) presets.size() - 1, presetIdx)]);
        proc->currentFactoryIndex = juce::jlimit (0, (int) presets.size() - 1, presetIdx);
        // "<pack>:<preset name>" takes a sound from a pack
        if (args.size() > 2 && args[2].containsChar (':'))
            for (auto& p : PresetLibrary::loadPacks (PresetLibrary::packFolder()))
                if (p.pack == args[2].upToFirstOccurrenceOf (":", false, false) && p.name == args[2].fromFirstOccurrenceOf (":", false, false))
                {
                    proc->applyPreset (p);
                    proc->currentFactoryIndex = -1;
                    break;
                }
        for (int i = 0; i < 3; ++i)      // the Lab page with something in it
            for (auto& p : factoryPresets)
                if (p.name == juce::StringArray { "Saturn Rings Pad", "Golden Ring Lead", "Cosmic Organ" }[i]) proc->lab.put (i, p);
        proc->lab.mix = 0.18f;
        proc->uiScale = 1.0f;
        proc->themeIndex.store (args.size() > 3 ? args[3].getIntValue() : 0);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc->createEditor());
        // run some audio so the displays have content
        std::vector<Note> notes { { 0.0, 3.0, 48, 0.8f }, { 0.0, 3.0, 55, 0.8f }, { 0.0, 3.0, 63, 0.8f } };
        float cpu = 0;
        render (*proc, notes, 1.5, sr, cpu);
        auto* pe = dynamic_cast<PlanetsEditor*> (ed.get());
        const int views = pe != nullptr ? pe->getNumScreenshotViews() : 1;
        for (int v = 0; v < views; ++v)
        {
            if (pe != nullptr) pe->showScreenshotView (v);
            if (pe != nullptr) pe->advanceForScreenshot();
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, shotScale);
            juce::PNGImageFormat png;
            const auto f = outDir.getChildFile ("view" + juce::String (v) + ".png");
            f.deleteFile();
            if (auto os = f.createOutputStream()) png.writeImageToStream (img, *os);
            std::printf ("wrote %s\n", f.getFullPathName().toRawUTF8());
        }
        if (pe != nullptr)
        {
            const auto file = outDir.getChildFile ("fullscreen.png");
            file.deleteFile();
            if (auto os = file.createOutputStream())
                juce::PNGImageFormat().writeImageToStream (pe->fullScreenSnapshot(), *os);
        }
        return 0;
    }

    if (cmd == "planets")
    {
        // contact sheet of every world as rendered by the plugin, plus the per-frame cost
        const juce::File outDir (args.size() > 1 ? args[1] : "shots");
        outDir.createDirectory();
        const int d = args.size() > 2 ? args[2].getIntValue() : 160;
        const int cols = 8, cell = (int) std::ceil (d * 1.5);
        const int rows = (planets::kNumPlanets + cols - 1) / cols;
        juce::Image sheet (juce::Image::ARGB, cols * cell, rows * cell, true);
        juce::Graphics g (sheet);
        g.fillAll (juce::Colour (0xff04050a));
        for (int i = 0; i < planets::kNumPlanets; ++i)
        {
            planets::PlanetRenderer r;
            r.setup (i, d);
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            for (int f = 0; f < 20; ++f)
            {
                juce::Image tmp (juce::Image::ARGB, r.canvasSize(), r.canvasSize(), true);
                juce::Graphics tg (tmp);
                r.draw (tg, { r.canvasSize() * 0.5f, r.canvasSize() * 0.5f }, 3.0 + f * 0.04, 0.5f);
            }
            const auto ms = (juce::Time::getMillisecondCounterHiRes() - t0) / 20.0;
            r.draw (g, { (float) ((i % cols) * cell + cell / 2), (float) ((i / cols) * cell + cell / 2) }, 3.0, 0.3f);
            std::printf ("%-12s %.2f ms/frame (canvas %d)\n", planets::planetInfo (i).id, ms, r.canvasSize());
            {
                // each world on its own transparent canvas, for illustrations
                juce::Image one (juce::Image::ARGB, r.canvasSize(), r.canvasSize(), true);
                {
                    juce::Graphics og (one);
                    r.draw (og, { r.canvasSize() * 0.5f, r.canvasSize() * 0.5f }, 3.0, 0.3f);
                }
                const auto of = outDir.getChildFile (juce::String::formatted ("world_%02d_", i) + planets::planetInfo (i).id + ".png");
                of.deleteFile();
                juce::PNGImageFormat png1;
                if (auto os1 = of.createOutputStream()) png1.writeImageToStream (one, *os1);
            }
        }
        juce::PNGImageFormat png;
        const auto f = outDir.getChildFile ("planets.png");
        f.deleteFile();
        if (auto os = f.createOutputStream()) png.writeImageToStream (sheet, *os);
        return 0;
    }

    std::printf ("usage: planets_render list | analyze [dir] [filter] | wav [dir] [filter] | bench [preset] | shot [dir] [preset]\n");
    return 1;
}
