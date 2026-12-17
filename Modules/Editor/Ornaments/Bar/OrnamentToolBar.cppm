export module SequenceTree.Editor:OrnamentToolBar;

import SequenceTree.Interface;
import SequenceTree.Standard;

/*
    OrnamentToolBar arranges the library and editing controls beside the ornament list.
    OrnamentSelectionPanel keeps the bar visible when the list is collapsed.
    OrnamentSelectionPanel and OrnamentBuildPanel assign the actions for their respective buttons.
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
