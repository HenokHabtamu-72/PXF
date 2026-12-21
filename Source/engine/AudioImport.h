#pragma once
#include "Wavetables.h"

namespace planets
{
namespace AudioImport
{
    inline constexpr auto fileFilter = "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg";

    // A drag may be queried repeatedly, before the host has written the file.
    inline bool acceptsDrop (const juce::StringArray& files)
    {
        if (files.size() != 1 || ! juce::File::isAbsolutePath (files[0])) return false;
        static const juce::WildcardFileFilter filter (fileFilter, {}, {});
        return filter.isFileSuitable (juce::File (files[0]));
    }

    struct Sound
    {
        std::vector<float> samples;
        double rate = 0;
    };
    Sound read (const juce::File&, double seconds);
    float period (const float* data, int n, float sampleRate, float& confidence);
    std::unique_ptr<Wavetable> analyse (const juce::File&);
}

// Per-instance table slots. A reader spans one process call or one UI paint.
// Old buffers are reclaimed only on the publishing thread, after all readers leave.
class UserTables
{
public:
    UserTables()
    {
        for (auto& p : pointers) p.store (nullptr);
        for (auto& s : status) s.store (0);
    }
    ~UserTables() { if (pool) pool->removeAllJobs (true, -1); }
    struct Reader
    {
        UserTables& owner;
        explicit Reader (UserTables& u) : owner (u) { ++owner.readers; }
        ~Reader() { --owner.readers; }
    };
    const Wavetable* get (int index) const noexcept { return pointers[(size_t) index].load(); }
    void load (int slot, const juce::String& path, bool background);
    juce::String pathFor (int slot) const;
    std::atomic<int> version { 0 };
    std::atomic<int> status[8] {};
private:
    std::atomic<int> readers { 0 };
    std::atomic<const Wavetable*> pointers[8] {};
    mutable std::mutex mutex;
    int generation[8] {};
    juce::String paths[8];
    std::unique_ptr<Wavetable> current[8];
    std::vector<std::unique_ptr<Wavetable>> retired;
    std::unique_ptr<juce::ThreadPool> pool;
};
}
