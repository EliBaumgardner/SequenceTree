export module SequenceTree.Editor:OrnamentToolBar;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import std;

/*
    OrnamentToolBar lets the user switch between composing an ornament and drawing its symbol. The
    toolbar stays accessible when the library list is hidden, leaving more room for the drawing.
*/

class OrnamentToolBar : public KitUI::Bar
{
public:

    explicit OrnamentToolBar(juce::UndoManager& undoManager);

    void resized() override;

    int narrowestHeight();

    static constexpr int barWidth = 22;

    static constexpr float insetRatio = 0.136f;

    KitUI::ButtonPane   libraryPane;
    KitUI::UndoRedoPane undoRedoPane;
    KitUI::ButtonPane   nodePane;
    KitUI::ButtonPane   symbolPane;
    KitUI::ButtonPane   publishPane;

    KitUI::IconButton* addButton     = nullptr;
    KitUI::IconButton* hostButton    = nullptr;
    KitUI::IconButton* nodeButton    = nullptr;
    KitUI::IconButton* symbolButton  = nullptr;
    KitUI::IconButton* publishButton = nullptr;

private:

    using PaneStack = std::vector<KitUI::ButtonPane*>;

    void configurePanes();

    KitUI::Bar::Layout makeLayout(const PaneStack& topPanes, const PaneStack& bottomPanes) const;

    static PaneStack shownPanes(const PaneStack& panes);

    static std::vector<KitUI::Bar::Group> groupsFor(const PaneStack& panes, int buttonHeight);
};
