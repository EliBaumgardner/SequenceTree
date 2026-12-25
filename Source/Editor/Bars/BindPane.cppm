export module SequenceTree.Editor:BindPane;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

/*
    BindPane sets how horizontal and vertical distance affect pitch and timing for newly drawn
    arrows. Each axis can control pitch, control time or have no musical effect. Existing
    connections keep the settings they were drawn with.
*/

class BindPane : public KitUI::ButtonPane, private juce::ValueTree::Listener
{
public:

    BindPane(juce::ValueTree canvasSettings, juce::UndoManager& undoManager);

private:

    struct BindAxis;
    struct FieldSpec;

    void configureAxis (BindAxis& axis, const juce::String& text);
    void configureField(KitUI::MenuFieldRow& field, juce::CachedValue<int>& property, const FieldSpec& spec);
    void toggleAxis    (BindAxis& axis);
    void showAxisMenu  (BindAxis& axis);

    void valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property) override;

    struct SpaceRow : juce::Component
    {
        explicit SpaceRow(juce::UndoManager& undoManager);

        void resized() override;
        void showTarget(ArrowInfo::Binding target);

        KitUI::MenuFieldRow millisecondsField;
        KitUI::MenuFieldRow semitonesField;
    };

    struct AxisProperties
    {
        juce::CachedValue<int>& binding;
        juce::CachedValue<int>& milliseconds;
        juce::CachedValue<int>& semitones;
        juce::CachedValue<int>& target;
    };

    struct BindAxis
    {
        KitUI::IconButton* button;

        SpaceRow spaceRow;

        AxisProperties properties;
    };

    struct FieldSpec
    {
        const char* label;
        const char* tooltip;

        int minimum;
        int maximum;
    };

    struct BindTarget
    {
        const char* label;

        ArrowInfo::Binding binding;
    };

    static constexpr std::array<BindTarget, 2> bindTargets {{
        { "pitch",    ArrowInfo::Binding::PitchBind },
        { "duration", ArrowInfo::Binding::DurationBind }
    }};

    static constexpr FieldSpec millisecondsSpec { "ms / grid",        "Milliseconds of duration one grid square adds", ArrowInfo::minimumMillisecondsPerSpace, ArrowInfo::maximumMillisecondsPerSpace };
    static constexpr FieldSpec semitonesSpec    { "semitones / grid", "Semitones of pitch one grid square adds",       ArrowInfo::minimumSemitonesPerSpace,    ArrowInfo::maximumSemitonesPerSpace };

    juce::ValueTree canvasSettings;

    CanvasSettingsProperties settings { canvasSettings };

    BindAxis xAxis;
    BindAxis yAxis;

    JuceKit::TreeWatcher settingsWatcher { *this, canvasSettings };
};
