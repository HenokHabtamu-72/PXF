#include "Session.h"

namespace planets::lab
{
Session::~Session()
{
    stopTimer();
    for (auto& job : jobs) job.search->cancel = true;
    if (worker.joinable()) worker.join();
}

// ------------------------------------------------------------------------------------------ morph
std::vector<int> Session::filledSlots() const
{
    std::vector<int> filled;
    for (int i = 0; i < numSlots; ++i)
        if (slots[(size_t) i].filled) filled.push_back (i);
    return filled;
}

void Session::put (int index, Preset sound)
{
    if (! juce::isPositiveAndBelow (index, numSlots)) return;
    drop (index);
    sound.factory = false;
    sound.file = juce::File();
    {
        const juce::ScopedLock sl (lock);
        auto& s = slots[(size_t) index];
        s.sound = std::move (sound);
        s.filled = true;
        s.waiting.clear();
    }
    ++version;
}

void Session::clearSlot (int index)
{
    if (! juce::isPositiveAndBelow (index, numSlots)) return;
    drop (index);
    {
        const juce::ScopedLock sl (lock);
        slots[(size_t) index] = {};
    }
    if (filledSlots().size() < 2) mix = 0;
    ++version;
}

int Session::fillFrom (const juce::Array<juce::File>& files, int firstSlot, const Preset& current)
{
    std::vector<int> order;
    if (juce::isPositiveAndBelow (firstSlot, numSlots)) order.push_back (firstSlot);
    for (int i = 0; i < numSlots; ++i)
        if (i != firstSlot && ! slots[(size_t) i].filled && slots[(size_t) i].waiting.isEmpty()) order.push_back (i);
    const int n = juce::jmin (files.size(), (int) order.size());
    for (int i = 0; i < n; ++i)
    {
        const int index = order[(size_t) i];
        clearSlot (index);
        auto search = std::make_unique<Search>();
        search->anchor = current;
        search->file = files[i];
        {
            const juce::ScopedLock sl (lock);
            slots[(size_t) index].waiting = files[i].getFileName();
        }
        add (std::move (search), index, files[i].getFileName());
    }
    return n;
}

float Session::positionOf (int index) const
{
    const auto filled = filledSlots();
    for (size_t i = 0; i < filled.size(); ++i)
        if (filled[i] == index) return filled.size() < 2 ? 0.0f : (float) i / (float) (filled.size() - 1);
    return -1;
}

static std::pair<size_t, float> placeOf (float mix, size_t count)
{
    const float at = clamp01 (mix) * (float) (count - 1);
    const auto first = juce::jmin ((size_t) at, count - 1);
    return { first, at - (float) first };
}

Preset Session::blend() const
{
    const auto filled = filledSlots();
    if (filled.empty()) return {};
    const auto [first, t] = placeOf (mix, filled.size());
    const auto& a = slots[(size_t) filled[first]].sound;
    return t < .001f || first + 1 >= filled.size() ? a : morph (a, slots[(size_t) filled[first + 1]].sound, t);
}

juce::String Session::mixLabel() const
{
    const auto filled = filledSlots();
    if (filled.size() < 2) return {};
    const auto letter = [&] (size_t i) { return juce::String::charToString ((juce::juce_wchar) ('A' + filled[i])); };
    const auto [first, t] = placeOf (mix, filled.size());
    const int b = juce::roundToInt (t * 100);
    if (b == 0 || first + 1 >= filled.size()) return letter (first);
    if (b == 100) return letter (first + 1);
    return letter (first) + " " + juce::String (100 - b) + "  " + letter (first + 1) + " " + juce::String (b);
}

// ----------------------------------------------------------------------------------------- results
void Session::evolve (const Preset& current, float amount, uint32_t seed)
{
    clearResults();
    auto search = std::make_unique<Search>();
    search->anchor = current;
    search->amount = amount;
    search->seed = seed;
    source = current.name;
    summary = "Rendering variations";
    add (std::move (search), -1, {});
}

void Session::match (const juce::File& file, const Preset& current)
{
    clearResults();
    auto search = std::make_unique<Search>();
    search->anchor = current;
    search->file = file;
    source = file.getFileName();
    fromFile = true;
    summary = "Matching audio";
    add (std::move (search), -1, source);
}

void Session::clearResults()
{
    drop (-1);
    results.clear();
    selected = -1;
    summary.clear();
    source.clear();
    fromFile = false;
    ++version;
}

bool Session::listBusy() const
{
    for (auto& job : jobs)
        if (job.slot < 0 && ! job.dropped) return true;
    return false;
}

float Session::listProgress() const
{
    return ! jobs.empty() && jobs.front().slot < 0 ? clamp01 (jobs.front().search->progress.load()) : 0.0f;
}

float Session::slotProgress (int index) const
{
    if (jobs.empty() || jobs.front().slot != index || jobs.front().dropped) return -1;
    return clamp01 (jobs.front().search->progress.load());
}

// ------------------------------------------------------------------------------------------- queue
void Session::add (std::unique_ptr<Search> search, int slotIndex, const juce::String& name)
{
    Job job;
    job.search = std::move (search);
    job.slot = slotIndex;
    job.name = name;
    jobs.push_back (std::move (job));
    ++version;
    poll();
    startTimerHz (20);
}

/** Forgets the work for one slot, or for the list. The running search stops at its next render. */
void Session::drop (int slotIndex)
{
    for (size_t i = jobs.size(); i-- > 0;)
    {
        if (jobs[i].slot != slotIndex) continue;
        if (i == 0 && worker.joinable()) { jobs[i].dropped = true; jobs[i].search->cancel = true; }
        else jobs.erase (jobs.begin() + (std::ptrdiff_t) i);
    }
}

void Session::cancelAll()
{
    drop (-1);
    for (int i = 0; i < numSlots; ++i)
    {
        drop (i);
        const juce::ScopedLock sl (lock);
        slots[(size_t) i].waiting.clear();
    }
    if (results.empty()) { source.clear(); summary = "Cancelled"; }
    ++version;
}

void Session::poll()
{
    juce::ValueTree arrived;
    {
        const juce::ScopedLock sl (lock);
        std::swap (arrived, pending);
    }
    if (arrived.isValid()) apply (arrived);
    if (worker.joinable() && jobs.front().search->done.load())
    {
        worker.join();
        const auto job = std::move (jobs.front());
        jobs.pop_front();
        if (! job.dropped)
        {
            auto& search = *job.search;
            if (job.slot < 0)
            {
                results = std::move (search.results);
                summary = search.message;
            }
            else
            {
                const juce::ScopedLock sl (lock);
                auto& s = slots[(size_t) job.slot];
                s.waiting.clear();
                if (! search.results.empty())
                {
                    s.sound = std::move (search.results.front().patch);
                    s.sound.name = search.file.getFileNameWithoutExtension();
                    s.filled = true;
                }
                else if (results.empty()) summary = "No sound found in " + job.name;
            }
        }
        ++version;
    }
    if (! worker.joinable() && ! jobs.empty())
        worker = std::thread ([search = jobs.front().search.get()] { search->run(); });
    if (jobs.empty()) stopTimer();
}

// ------------------------------------------------------------------------------------------- state
juce::ValueTree Session::toTree() const
{
    const juce::ScopedLock sl (lock);
    if (pending.isValid()) return pending.createCopy();
    juce::ValueTree t ("LAB");
    t.setProperty ("mix", mix, nullptr);
    for (int i = 0; i < numSlots; ++i)
    {
        if (! slots[(size_t) i].filled) continue;
        auto sound = slots[(size_t) i].sound.toTree();
        sound.setProperty ("slot", i, nullptr);
        t.appendChild (sound, nullptr);
    }
    return t;
}

void Session::fromTree (const juce::ValueTree& t)
{
    if (juce::MessageManager::existsAndIsCurrentThread()) { apply (t); return; }
    const juce::ScopedLock sl (lock);
    pending = t.isValid() ? t.createCopy() : juce::ValueTree ("LAB");
}

void Session::apply (const juce::ValueTree& t)
{
    cancelAll();
    clearResults();
    const juce::ScopedLock sl (lock);
    for (auto& s : slots) s = {};
    mix = clamp01 ((float) t.getProperty ("mix", 0.0f));
    for (auto child : t)
    {
        const int i = (int) child.getProperty ("slot", -1);
        if (! child.hasType ("PLANETSPRESET") || ! juce::isPositiveAndBelow (i, numSlots)) continue;
        slots[(size_t) i].sound = Preset::fromTree (child);
        slots[(size_t) i].filled = true;
    }
    ++version;
}
}
