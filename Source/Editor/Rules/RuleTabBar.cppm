export module SequenceTree.Editor:RuleTabBar;

import "Libraries/JuceInterface.h";

/*
    RuleTabBar lays out the open rule tabs and the playback and editing controls above the script
    editor. TraversalRulesWindow supplies the tabs and handles the actions the user selects.
*/

class RuleTabBar : public KitUI::Bar
{
public:

    RuleTabBar();

    void resized () override;

    static constexpr int preferredHeight = KitUI::Theme::barHeight;

    KitUI::TabBar tabStrip;

    KitUI::ButtonPane transportPane;
    KitUI::ButtonPane undoRedoPane;

private:

    void paintOverBar(juce::Graphics& graphics) override;
};
