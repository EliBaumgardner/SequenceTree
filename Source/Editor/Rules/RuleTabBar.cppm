export module SequenceTree.Editor:RuleTabBar;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;

/*
    RuleTabBar lets the user switch between open scripts and choose which rule directs playback. A
    separate mark identifies the playing rule, so the user can inspect an unfinished script
    without losing track of the one they hear.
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
