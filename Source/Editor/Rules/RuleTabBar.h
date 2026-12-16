#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <ArsNovaUI/Bars/Bar.h>
#include <ArsNovaUI/Bars/TabBar.h>
#include <ArsNovaUI/Buttons/ButtonPane.h>

/*
    RuleTabBar lays out the open rule tabs and the playback and editing controls above the script
    editor. TraversalRulesWindow supplies the tabs and handles the actions the user selects.
*/

class RuleTabBar : public ArsNovaUI::Bar
{
public:

    RuleTabBar();

    void resized () override;

    static constexpr int preferredHeight = ArsNovaUI::Theme::barHeight;

    ArsNovaUI::TabBar tabStrip;

    ArsNovaUI::ButtonPane transportPane;
    ArsNovaUI::ButtonPane undoRedoPane;

private:

    void paintOverBar(juce::Graphics& graphics) override;
};
