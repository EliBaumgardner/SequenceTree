#pragma once

#include <ArsNovaUI/Buttons/ButtonPane.h>
#include <ArsNovaUI/Buttons/IconButton.h>
#include "Editor/Bars/MenuFieldRow.h"
#include "Core/Model/ArrowInfo.h"
#include "Processor/Document/ValueTreeIdentifiers.h"

#include <array>

/*
    The two bind buttons on the bottom bar, X and Y, which set what the length of each new arrow
    means. Clicking a button turns its direction's binding on or off; right-clicking it opens a menu
    that stays open while it chooses whether that direction sets pitch or duration, and shows one
    field for what a grid square along it means: milliseconds when it sets duration, whole semitones
    when it sets pitch, switching as the choice changes. Each direction
    keeps both values, so switching between pitch and duration loses neither. The choices are kept
    in the canvas settings that every new arrow starts from, so they are saved with the patch, and
    the buttons show the stored state whenever it changes.

    BottomBar owns it.
*/

class BindPane : public ArsNovaUI::ButtonPane, private juce::ValueTree::Listener
{
public:

    BindPane(juce::ValueTree canvasSettings, juce::UndoManager& undoManager);

    ~BindPane() override;

private:

    struct BindAxis;

    void configureAxis(BindAxis& axis, const juce::String& text);
    void configureField(MenuFieldRow& field, const juce::Identifier& property, const juce::String& label,
                        const juce::String& tooltip, int lowest, int highest);
    void toggleAxis   (BindAxis& axis);
    void showAxisMenu (BindAxis& axis);

    void valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property) override;

    struct SpaceRow : juce::Component
    {
        explicit SpaceRow(juce::UndoManager& undoManager);

        void resized() override;
        void showTarget(ArrowInfo::Binding target);

        MenuFieldRow millisecondsField;
        MenuFieldRow semitonesField;
    };

    struct BindAxis
    {
        ArsNovaUI::IconButton* button;

        SpaceRow spaceRow;

        juce::Identifier bindingProperty;
        juce::Identifier millisecondsProperty;
        juce::Identifier semitonesProperty;
        juce::Identifier targetProperty;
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

    juce::ValueTree canvasSettings;

    BindAxis xAxis;
    BindAxis yAxis;
};
