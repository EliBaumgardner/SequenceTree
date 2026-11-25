#pragma once

#include <ArsNovaUI/Buttons/ButtonPane.h>
#include <ArsNovaUI/Buttons/IconButton.h>
#include "Editor/Bars/MenuFieldRow.h"
#include "Core/Model/ArrowInfo.h"
#include "Processor/Document/ValueTreeIdentifiers.h"

#include <array>

/*
    The two bind buttons on the bottom bar, X and Y, which set what the length of each new arrow
    means. Clicking a button turns its direction's binding on or off; right-clicking it chooses
    whether that direction sets pitch or duration, and sets a multiplier from 0.25x to 4x in quarter
    steps. The choices are kept in the canvas settings that every new arrow starts from, so they are
    saved with the patch, and the buttons show the stored state whenever it changes.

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
    void toggleAxis   (BindAxis& axis);
    void showAxisMenu (BindAxis& axis);

    void valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property) override;

    struct BindAxis
    {
        ArsNovaUI::IconButton* button;

        MenuFieldRow multiplierField;

        juce::Identifier bindingProperty;
        juce::Identifier multiplierProperty;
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

    static constexpr double minimumBindMultiplier  = 0.25;
    static constexpr double maximumBindMultiplier  = 4.0;
    static constexpr double bindMultiplierInterval = 0.25;

    juce::ValueTree canvasSettings;

    BindAxis xAxis;
    BindAxis yAxis;
};
