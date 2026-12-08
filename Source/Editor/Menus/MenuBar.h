#pragma once

#include <ArsNovaUI/Bars/Bar.h>
#include <ArsNovaUI/Buttons/IconButton.h>

/*
    The vertical bar of icons at the side of the editor: settings, then node, traversal and terminal
    (the rules), with a marker beside the icon whose panel is open. It only holds and lays out the
    buttons; MenuArea decides what each one does.
*/

class NodeCanvas;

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
