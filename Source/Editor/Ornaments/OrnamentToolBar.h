#pragma once

#include <ArsNovaUI/Bars/Bar.h>
#include <ArsNovaUI/Buttons/ButtonPane.h>
#include <vector>

/*
    The vertical bar of tools down the inner side of the ornament window's list panel, drawn like
    the application's other bars: flat button panes with a line between neighbouring groups.
    The library and history buttons (add to the library, undo and redo) stack from the top, and
    the ornament tools (the host and node tools, switching to the symbol view, publish) stack
    from the bottom. It only holds the button panes and places the shown ones, while
    OrnamentBuildPanel and OrnamentSelectionPanel decide what each button does.

    OrnamentSelectionPanel owns it so it stays beside the resizer when the panel is dragged shut.
*/

class OrnamentToolBar : public ArsNovaUI::Bar
{
public:

    OrnamentToolBar();

    void resized() override;

    int narrowestHeight() const;

    static constexpr int barWidth = 22;

    static constexpr float insetRatio = 0.136f;

    ArsNovaUI::ButtonPane libraryPane;
    ArsNovaUI::ButtonPane undoRedoPane;
    ArsNovaUI::ButtonPane nodePane;
    ArsNovaUI::ButtonPane symbolPane;
    ArsNovaUI::ButtonPane publishPane;

    ArsNovaUI::IconButton* addButton     = nullptr;
    ArsNovaUI::IconButton* hostButton    = nullptr;
    ArsNovaUI::IconButton* nodeButton    = nullptr;
    ArsNovaUI::IconButton* symbolButton  = nullptr;
    ArsNovaUI::IconButton* publishButton = nullptr;

protected:

    void paintOverBar(juce::Graphics& graphics) override;

private:

    using PaneStack      = std::vector<ArsNovaUI::ButtonPane*>;
    using ConstPaneStack = std::vector<const ArsNovaUI::ButtonPane*>;

    void configurePanes();

    void placeStack(const PaneStack& stack, juce::Rectangle<int> area, const ArsNovaUI::ButtonPane::Grid& grid);

    static PaneStack shownPanes(const PaneStack& stack);

    static ArsNovaUI::ButtonPane::Grid gridForWidth(int paneWidth);

    static int paneHeight(const ArsNovaUI::ButtonPane& pane, const ArsNovaUI::ButtonPane::Grid& grid);

    static int stackHeight(const ConstPaneStack& stack, const ArsNovaUI::ButtonPane::Grid& grid);

    static constexpr int dividerWidth      = 1;
    static constexpr int dividerSeparation = unrelatedItemSpace * 2 + dividerWidth;

    static constexpr float dividerWidthRatio = 0.6f;

    std::vector<int> dividerPositions;
};
