#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <ArsNovaUI/Bars/Bar.h>
#include <ArsNovaUI/Bars/TabBar.h>
#include <ArsNovaUI/Buttons/ButtonPane.h>

/*
    The bar across the top of the rules window: the tabs of the open rules on the left and the play,
    undo and redo buttons on the right, with a border along its bottom edge. It only lays these out;
    TraversalRulesWindow fills and wires them.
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
