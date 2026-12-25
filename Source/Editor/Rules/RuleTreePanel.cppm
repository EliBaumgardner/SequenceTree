export module SequenceTree.Editor:RuleTreePanel;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import :RuleTreeView;

/*
    RuleTreePanel provides the search and folder controls for the patch's script browser.
    Filtering reveals matching scripts inside closed folders. Clearing the search restores the
    previous view without reorganising the patch.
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

    KitUI::IconButton addButton;
    KitUI::IconButton moreButton;

    juce::TextEditor filterEditor;

    juce::Viewport viewport;
};
