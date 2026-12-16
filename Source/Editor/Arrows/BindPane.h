#pragma once

#include <ArsNovaUI/Buttons/ButtonPane.h>
#include <ArsNovaUI/Buttons/IconButton.h>
#include <ArsNovaUI/Menus/MenuFieldRow.h>
#include "Core/Model/ArrowInfo.h"
#include "Processor/Document/Schema/ValueTreeIdentifiers.h"

#include <array>

/*
    BindPane sets how new arrows translate horizontal and vertical distance into music. The X and
    Y buttons on BottomBar control the two directions independently.

    BindPane::showAxisMenu lets the user assign milliseconds or semitones to one grid space. The
    patch retains both values when the user switches between duration and pitch.
*/

class BindPane : public ArsNovaUI::ButtonPane, private juce::ValueTree::Listener
{
public:

    BindPane(juce::ValueTree canvasSettings, juce::UndoManager& undoManager);

    ~BindPane() override;

private:

    struct BindAxis;
    struct FieldSpec;

    void configureAxis (BindAxis& axis, const juce::String& text);
    void configureField(ArsNovaUI::MenuFieldRow& field, const juce::Identifier& property, const FieldSpec& spec);
    void toggleAxis    (BindAxis& axis);
    void showAxisMenu  (BindAxis& axis);

    void valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property) override;

    struct SpaceRow : juce::Component
    {
        explicit SpaceRow(juce::UndoManager& undoManager);

        void resized() override;
        void showTarget(ArrowInfo::Binding target);

        ArsNovaUI::MenuFieldRow millisecondsField;
        ArsNovaUI::MenuFieldRow semitonesField;
    };

    struct AxisProperties
    {
        juce::Identifier binding;
        juce::Identifier milliseconds;
        juce::Identifier semitones;
        juce::Identifier target;
    };

    struct BindAxis
    {
        ArsNovaUI::IconButton* button;

        SpaceRow spaceRow;

        AxisProperties properties {};
    };

    struct FieldSpec
    {
        const char* label;
        const char* tooltip;

        int lowest;
        int highest;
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

    BindAxis xAxis;
    BindAxis yAxis;
};
