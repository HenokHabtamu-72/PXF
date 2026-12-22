#pragma once

#include "Widgets.h"
#include <future>
#include "../engine/Modulators.h"

class PlanetsProcessor;

namespace planets
{
struct GrainSource;

/** One tab of the SYNTH system. */
class Page : public juce::Component
{
public:
    explicit Page (PlanetsProcessor& p) : proc (p) {}
    /** ~30 Hz while visible. */
    virtual void refresh();
    /** After a preset or state load. */
    virtual void stateChanged() {}

protected:
    Knob& addKnob (juce::Component& parent, const juce::String& id, const juce::String& label = {});
    ChoiceBox& addChoice (juce::Component& parent, const juce::String& id);
    Switch& addSwitch (juce::Component& parent, const juce::String& id, const juce::String& caption = {});
    float value (const juce::String& id) const;

    PlanetsProcessor& proc;
    juce::OwnedArray<juce::Component> owned;
    juce::Array<Knob*> knobs;
};

// --------------------------------------------------------------------------------------------
class OscDisplay : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    OscDisplay (PlanetsProcessor& p, int osc);
    ~OscDisplay() override;
    void visibilityChanged() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool hitTest (int x, int y) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;
    void importFile (const juce::File&);
    int revision = -1;
    void paint (juce::Graphics&) override;
    void refresh();
private:
    struct GrainLoad
    {
        juce::File file;
        juce::String error;
        std::unique_ptr<GrainSource> sample;
        int presetVersion;
    };
    std::future<GrainLoad> pendingGrain;
    juce::String dragName;
    void timerCallback() override;
    void endScan();
    juce::Rectangle<float> scanBounds() const;
    juce::RangedAudioParameter* scanning = nullptr;
    float startPosition = 0.0f;
    float scanInset = 12.0f;
    bool absoluteScan = false;
    void paintTable (juce::Graphics&, juce::Rectangle<float>, int table, float pos);
    void paintGrains (juce::Graphics&, juce::Rectangle<float>);
    void paintAdditive (juce::Graphics&, juce::Rectangle<float>);
    void paintCycle (juce::Graphics&, juce::Rectangle<float>, int engine);
    void paintModal (juce::Graphics&, juce::Rectangle<float>);   // ModalView.cpp
    float pv (const char* suffix) const;

    PlanetsProcessor& proc;
    int o;
    juce::String pre;
    int cachedTable = -1, cachedFrames = 0;
    std::vector<std::vector<float>> frames;
    const GrainSource* cachedSrc = nullptr;
    std::vector<float> peaks;
    float lastHash = 0.0f;
};

class OscPage : public Page
{
public:
    explicit OscPage (PlanetsProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh() override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    struct Card { juce::Rectangle<int> r; Switch* on; ChoiceBox* engine; Knob *level, *pan, *oct, *semi; ChoiceBox* route; };
    struct Detail
    {
        juce::Component holder;
        std::unique_ptr<OscDisplay> display;
        ChoiceBox *table, *grSrc, *fmWave, *warp1, *warp2, *modSrc, *uniMode;
        juce::TextButton load { "Load sample" };
        juce::Label capFm, capW1, capW2, capSrc, capUni;
        juce::Array<juce::Component*> wt, an, fm, add, gr;
        juce::Array<juce::Component*> modal;  // Modal engine controls (row 1, header combos, row 2)
        juce::Array<juce::Component*> classic;   // warp, phase and unison controls the modal engine does not use
        juce::Array<juce::Component*> chaos;  // Chaos engine controls
        juce::Array<juce::Component*> spec;   // Spectral engine controls
        juce::Array<juce::Component*> smp;    // Sample engine knobs
        ChoiceBox *grPlay, *smpLoop, *smpSlice;
        Switch *smpTrack, *smpReverse;
        juce::Label capLoop, capSlice;
        Knob *pos, *w1, *w2, *phase, *phaseRand, *uni, *detune, *blend, *width, *drift, *fine, *coarse;
        Switch* retrig;
        int shownEngine = -1;
    };
    void select (int i);
    void layoutDetail (Detail& d, int osc);
    void chooseSample (int osc);

    std::array<Card, 4> cards {};
    std::array<std::unique_ptr<Detail>, 4> details;
    int selected = 0, lastWave = -1;
    float lastOnHash = -1.0f;
    juce::Rectangle<int> left, centre, right, subR, noiseR, scopeR;
    juce::Component subHolder, noiseHolder;
    std::unique_ptr<juce::FileChooser> chooser;
    std::vector<float> scopeBuf;
};

// --------------------------------------------------------------------------------------------
class FilterPage : public Page
{
public:
    explicit FilterPage (PlanetsProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh() override;
private:
    struct Unit { juce::Rectangle<int> r, graph; Switch* on; ChoiceBox* type; Knob *cut, *res, *drive, *aux, *key, *mix, *stereo, *gain; };
    std::array<Unit, 3> units {};
    juce::Rectangle<int> routeR;
    ChoiceBox* mode = nullptr;
    std::array<ChoiceBox*, 6> routes {};
    std::array<juce::Label, 6> routeLabels;
    float lastHash = 0.0f;
};

// --------------------------------------------------------------------------------------------
class LfoEditor : public juce::Component
{
public:
    LfoEditor (PlanetsProcessor& p);
    void setLfo (int i) { lfo = i; pts = {}; repaint(); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void refresh();
    int grid = 8;
private:
    juce::Point<float> toScreen (float x, float y) const;
    juce::Point<float> fromScreen (juce::Point<float>) const;
    void push();
    PlanetsProcessor& proc;
    int lfo = 0;
    std::vector<LfoPoint> pts;
    int drag = -1, curveSeg = -1;
    float curveStart = 0.0f, phase = 0.0f;
    int seenVersion = -1;
};

class ModPage : public Page
{
public:
    explicit ModPage (PlanetsProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh() override;
    void stateChanged() override;
private:
    void selectEnv (int i);
    void selectLfo (int i);
    juce::Rectangle<int> envR, envGraph, lfoR, orbR;
    juce::OwnedArray<juce::TextButton> envTabs, lfoTabs;
    std::array<juce::Component, 4> envHolders;
    std::array<juce::Component, 8> lfoHolders;
    std::array<juce::Component, 4> orbHolders;
    std::array<juce::Rectangle<int>, 4> orbView;
    std::unique_ptr<LfoEditor> editor;
    juce::ComboBox shapeLib, gridBox;
    ChoiceBox *gravityLockBox = nullptr;
    Knob* gravity = nullptr;
    int env = 0, lfoSel = 0;
    std::array<float, 4> ox {}, oy {}, oz {};
    float lastEnvHash = 0.0f;
};

// --------------------------------------------------------------------------------------------
class MatrixPage : public Page
{
public:
    explicit MatrixPage (PlanetsProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh() override;
    void stateChanged() override { rebuild(); }
private:
    struct Row : public juce::Component
    {
        juce::ComboBox src, aux;
        juce::TextButton dest;
        juce::Slider amount, curve;
        juce::ToggleButton bipolar;
        juce::TextButton remove { "x" };
        int slot = 0;
        void resized() override;
        void paint (juce::Graphics&) override;
    };
    void rebuild();
    void pushRow (int slot);
    void chooseDest (int slot);
    juce::Viewport view;
    juce::Component list;
    juce::OwnedArray<Row> rows;
    juce::TextButton clearAll { "Clear all" };
    int seenVersion = -1;
    bool updating = false;
};

// --------------------------------------------------------------------------------------------
class FxPage : public Page
{
public:
    explicit FxPage (PlanetsProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh() override;
    void stateChanged() override { layoutRack(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    struct FxPanel : public juce::Component
    {
        int fx = 0;
        Switch* on = nullptr;
        ChoiceBox* chain = nullptr;
        std::unique_ptr<juce::TextButton> add;   // adds another copy of this effect
        struct Control { juce::Component* c; juce::String id; int width; };
        std::vector<Control> controls;
        /** Places the controls that are in use, in as many rows as they need, and returns the height. */
        int arrange (const FxPage& page, int width);
        void paint (juce::Graphics&) override;
        void resized() override;
    };
    /** How much of each source goes to the main chain and to chains A and B. */
    struct SendsPanel : public juce::Component
    {
        struct Row { juce::String name, on; juce::Array<Knob*> knobs; juce::Rectangle<int> r; bool shown = false; };
        std::vector<Row> rows;
        int arrange (const FxPage& page, int width);
        void paint (juce::Graphics&) override;
    };
    void layoutRack();
    bool wanted (int fx, const juce::String& id) const;
    bool usesChains() const;
    int64_t shape() const;               // changes when the rack needs a new layout
    bool isOn (int fx) const;
    void duplicate (int fx);
    juce::Rectangle<int> listR, rackR;
    std::array<juce::Rectangle<int>, kNumFx> rowR {};
    std::array<Switch*, kNumFx> rowSwitch {};
    std::array<FxPanel*, kNumFx> panels {};
    juce::Viewport view;
    juce::Component rack;
    SendsPanel sends;
    int64_t lastShape = 0;
    int dragFrom = -1, dragTo = -1;      // positions in the full chain
    std::vector<int> rows;               // chain positions shown in the list
    std::array<bool, kNumFx> lastOn {};
    std::array<int, kNumFx> lastOrder {};
};

// --------------------------------------------------------------------------------------------
class BodyStrings;

class GlobalPage : public Page
{
public:
    explicit GlobalPage (PlanetsProcessor& p);
    ~GlobalPage() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh() override;
private:
    juce::Rectangle<int> arpR, voiceR, masterR, bodyR, macroR;
    juce::Component arpH, voiceH, masterH, bodyH;
    std::unique_ptr<BodyStrings> strings;   // BodyView.h
    int shownVoices = 0;                    // drawn in the Voice panel header
    std::vector<float> scope;
    int lastNote = -1;
};
} // namespace planets
