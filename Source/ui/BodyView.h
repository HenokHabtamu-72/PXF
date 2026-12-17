#pragma once

#include "Widgets.h"
#include "../engine/PhysicalEngine.h"

class PlanetsProcessor;

namespace planets
{
/** The shared resonant body: one string per tuned note, lit and trembling with the energy it still holds. */
class BodyStrings : public juce::Component
{
public:
    explicit BodyStrings (PlanetsProcessor& p);
    void paint (juce::Graphics&) override;
    /** ~30 Hz from the page. */
    void refresh();

private:
    PlanetsProcessor& proc;
    std::array<float, kBodyStrings> level {}, note {}, phase {};
    int count = 0;
    bool moving = true;
};
} // namespace planets
