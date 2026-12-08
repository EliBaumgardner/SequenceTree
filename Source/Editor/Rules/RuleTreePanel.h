#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <ArsNovaUI/Buttons/IconButton.h>

#include "RuleTreeView.h"

/*
    The side panel of the rules window: a header with a button for a new rule and a menu (new rule,
    new folder, expand or collapse all folders), the scrolling list of rules in their folders, and a
    filter field along the bottom that narrows the list by name. TraversalRulesWindow owns it.
*/

class RuleTreePanel : public juce::Component
{
public:

    RuleTreePanel(TraversalRuleState& traversalRuleState, juce::UndoManager& undoManager);

    void paint(juce::Graphics& graphics) override;
    void resized () override;

    void lookAndFeelChanged() override;

    static constexpr int headerInset     = 3;
    static constexpr int separatorHeight = 1;

    RuleTreeView treeView;

private:

    void configureHeaderControls();

    void showMoreMenu();

    ArsNovaUI::IconButton addButton;
    ArsNovaUI::IconButton moreButton;

    juce::TextEditor filterEditor;

    juce::Viewport viewport;
};
