#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <ArsNovaUI/Buttons/IconButton.h>

#include "RuleTreeView.h"

/*
    RuleTreePanel is the rule browser in TraversalRulesWindow. The panel supplies the controls for
    creating rules and folders. Its filter field narrows the list shown by RuleTreeView to rules
    with matching names.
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
