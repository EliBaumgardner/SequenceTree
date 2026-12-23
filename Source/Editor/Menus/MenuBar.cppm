module SequenceTree.Editor:MenuBar;

import "Libraries/JuceInterface.h";
import :NodeCanvas;

/*
    MenuBar arranges the buttons along the side of the graph editor and marks the open panel.
    MenuArea handles button clicks and decides which panel or window to show.
*/

class MenuBar : public KitUI::Bar
{
public:
    void configureIcons();

    explicit MenuBar(NodeCanvas& nodeCanvas);

    int narrowestHeight(int barWidth) const;

    KitUI::IconButton treeIcon;
    KitUI::IconButton settingsIcon;
    KitUI::IconButton nodeIcon;
    KitUI::IconButton traversalIcon;
    KitUI::IconButton terminalIcon;

    static constexpr float iconInsetRatio   = 0.167f;
    static constexpr float groupGapRatio    = 0.75f;
    static constexpr float markerInsetRatio = 0.22f;

private:

    struct IconColumn;

    void paintOverBar(juce::Graphics& graphics) override;
    void resized     ()                         override;

    static IconColumn columnFor(int iconWidth);

    struct IconColumn
    {
        int iconHeight = 0;

        int nodeY      = 0;
        int traversalY = 0;
        int terminalY  = 0;

        int height = 0;
    };
};
