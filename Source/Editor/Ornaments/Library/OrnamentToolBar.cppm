export module SequenceTree.Editor:OrnamentToolBar;

import "Libraries/JuceInterface.h";
import std;

/*
    OrnamentToolBar arranges the library and editing controls beside the ornament list.
    OrnamentSelectionPanel keeps the bar visible when the list is collapsed.
    OrnamentSelectionPanel and OrnamentBuildPanel assign the actions for their respective buttons.
*/

class OrnamentToolBar : public KitUI::Bar
{
public:

    OrnamentToolBar();

    void resized() override;

    int narrowestHeight() const;

    static constexpr int barWidth = 22;

    static constexpr float insetRatio = 0.136f;

    KitUI::ButtonPane libraryPane;
    KitUI::ButtonPane undoRedoPane;
    KitUI::ButtonPane nodePane;
    KitUI::ButtonPane symbolPane;
    KitUI::ButtonPane publishPane;

    KitUI::IconButton* addButton         = nullptr;
    KitUI::IconButton* hostButton        = nullptr;
    KitUI::IconButton* nodeButton        = nullptr;
    KitUI::IconButton* symbolButton      = nullptr;
    KitUI::IconButton* publishButton = nullptr;

protected:

    void paintOverBar(juce::Graphics& graphics) override;

private:

    using PaneStack      = std::vector<KitUI::ButtonPane*>;
    using ConstPaneStack = std::vector<const KitUI::ButtonPane*>;

    void configurePanes();

    void placeStack(const PaneStack& stack, juce::Rectangle<int> area, const KitUI::ButtonPane::Grid& grid);

    static PaneStack shownPanes(const PaneStack& stack);

    static KitUI::ButtonPane::Grid gridForWidth(int paneWidth);

    static int paneHeight(const KitUI::ButtonPane& pane, const KitUI::ButtonPane::Grid& grid);

    static int stackHeight(const ConstPaneStack& stack, const KitUI::ButtonPane::Grid& grid);

    static constexpr int dividerWidth      = 1;
    static constexpr int dividerSeparation = unrelatedItemSpace * 2 + dividerWidth;

    static constexpr float dividerWidthRatio = 0.6f;

    std::vector<int> dividerPositions;
};
