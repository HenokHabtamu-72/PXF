#pragma once
#include "Lab.h"
#include <juce_events/juce_events.h>
#include <deque>
#include <thread>

namespace planets::lab
{
/**
    What the Lab is working on: the morph slots, the queue of sounds to analyse and the list of results.
    The processor owns it, so closing the window loses nothing. Message thread only; the searches run on
    a worker thread, one after another.
*/
class Session : private juce::Timer
{
public:
    static constexpr int numSlots = 4;

    struct Slot
    {
        bool filled = false;
        Preset sound;
        juce::String waiting;        // the file being matched for this slot
    };

    Session() = default;
    ~Session() override;

    // ---- morph -------------------------------------------------------------------------------
    const Slot& slot (int i) const { return slots[(size_t) i]; }
    /** The slots that hold a sound, in order. */
    std::vector<int> filledSlots() const;
    void put (int slot, Preset sound);
    void clearSlot (int slot);
    /** Matches every file and keeps the results in slots: the given one first, then the empty ones.
        Returns how many files found a place. */
    int fillFrom (const juce::Array<juce::File>& files, int firstSlot, const Preset& current);
    /** 0 = the first filled slot, 1 = the last. */
    float mix = 0.0f;
    /** The position of a slot on the mix control, or -1. */
    float positionOf (int slot) const;
    /** The sound at the mix position. Needs one filled slot. */
    Preset blend() const;
    juce::String mixLabel() const;

    // ---- the result list -----------------------------------------------------------------------
    void evolve (const Preset& current, float amount, uint32_t seed);
    void match (const juce::File&, const Preset& current);
    void clearResults();
    bool listBusy() const;           // a search for the list is running or waiting
    float listProgress() const;
    std::vector<Result> results;
    int selected = -1;
    juce::String summary, source;    // source: the sound the list was made from
    bool fromFile = false;           // the source is a recording

    // ---- queue ---------------------------------------------------------------------------------
    bool busy() const { return ! jobs.empty(); }
    void cancelAll();
    /** Collects finished work and starts the next search. Runs from a timer; tests may call it. */
    void poll();
    /** Progress of the search for this slot, or -1 while it waits for its turn. */
    float slotProgress (int slot) const;
    /** Bumped on every change. */
    int version = 0;

    /** Both may be called from any thread: a state that arrives elsewhere is taken over at the next poll. */
    juce::ValueTree toTree() const;
    void fromTree (const juce::ValueTree&);

private:
    struct Job
    {
        std::unique_ptr<Search> search;
        int slot = -1;               // -1 = the result list
        juce::String name;
        bool dropped = false;        // cancelled: ignore what it found
    };
    void add (std::unique_ptr<Search>, int slot, const juce::String& name);
    void drop (int slot);
    void apply (const juce::ValueTree&);
    juce::ValueTree pending;              // under the lock
    void timerCallback() override { poll(); }

    mutable juce::CriticalSection lock;   // the host may ask for the state from another thread
    std::array<Slot, numSlots> slots;
    std::deque<Job> jobs;                 // the first one is running while the worker is joinable
    std::thread worker;

    JUCE_DECLARE_NON_COPYABLE (Session)
};
}
