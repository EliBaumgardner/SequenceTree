export module SequenceTree.Editor:RuleTabBar;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;

/*
    RuleTabBar lets the user switch between open scripts and choose which rule directs playback. A
    separate mark identifies the playing rule, so the user can inspect an unfinished script
    without losing track of the one they hear. Its Undo and Redo buttons step through the rules'
    own history, which holds typed text, renames, moves and edits made outside the plugin.
*/

class RuleTabBar : public KitUI::Bar
{
public:

    explicit RuleTabBar(juce::UndoManager& undoManager);

    void resized () override;

    static constexpr int preferredHeight = KitUI::Theme::barHeight;

    KitUI::TabBar tabStrip;

    KitUI::ButtonPane transportPane;

    KitUI::UndoRedoPane undoRedoPane;

private:

    void paintOverBar(juce::Graphics& graphics) override;
};
