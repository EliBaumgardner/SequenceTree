module SequenceTree.Editor:MenuBar;

import "Libraries/JuceInterface.h";
import :NodeCanvas;

/*
    MenuBar arranges the buttons along the side of the graph editor and marks the open panel.
    MenuArea handles button clicks and decides which panel or window to show.
*/

class MenuBar : public ArsNovaUI::Bar
{
public:
    void configureIcons();

    explicit MenuBar(NodeCanvas& nodeCanvas);

    ArsNovaUI::IconButton treeIcon;
    ArsNovaUI::IconButton settingsIcon;
    ArsNovaUI::IconButton nodeIcon;
    ArsNovaUI::IconButton traversalIcon;
    ArsNovaUI::IconButton terminalIcon;

    static constexpr float iconInsetRatio = 0.167f;
    static constexpr float groupGapRatio    = 0.75f;
    static constexpr float markerInsetRatio = 0.22f;

private:

    void paintOverBar(juce::Graphics& graphics) override;
    void resized () override;
};
