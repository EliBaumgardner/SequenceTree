export module SequenceTree.Editor:OrnamentBuildPanel;

import "Libraries/JuceInterface.h";
import SequenceTree.Processor;

import :FigureDocument;
import :OrnamentCanvas;
import :OrnamentFigureController;
import :OrnamentSymbolEditor;
import :OrnamentToolBar;

/*
    OrnamentBuildPanel edits the ornament selected in OrnamentSelectionPanel. The figure
    determines which notes play. The symbol identifies the ornament on the graph.
    OrnamentBuildPanel::showActiveOrnament loads both views when the selection changes.

    OrnamentToolBar chooses what a click in the figure does. OrnamentBuildPanel::wireToolSelection
    links its buttons and OrnamentFigureController in both directions, so a button always shows the
    tool in use, also when the controller changes the tool itself after a host was chosen.

    OrnamentBuildPanel::publishOrnament saves the completed ornament to its library on disk.
*/

class OrnamentBuildPanel : public juce::Component, private juce::ValueTree::Listener
{
public:

    OrnamentBuildPanel(OrnamentLibraries& ornamentLibraries, PublishedLibraries& publishedLibraries, juce::ValueTree canvasSettings,
                       juce::UndoManager& undoManager, OrnamentToolBar& toolBar);
    ~OrnamentBuildPanel() override;

    void paint  (juce::Graphics& graphics) override;
    void resized() override;

    int minimumWidth() const;

    enum class BuildView { Figure, Symbol };

    static constexpr int nameHeight       = 20;
    static constexpr int nameInset        = 6;
    static constexpr int minimumNameWidth = 48;

    static constexpr float nameWidthRatio = 0.22f;

    FigureDocument           document;
    OrnamentCanvas           canvas;
    KitUI::DynamicPort       port;
    OrnamentFigureController controller;

    juce::ValueTree ornament;
    BuildView       view = BuildView::Figure;

private:

    void applyView         ();
    void showActiveOrnament();
    void refreshFigure     ();
    void publishOrnament   ();

    void valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property) override;
    void valueTreeChildAdded     (juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved   (juce::ValueTree& parent, juce::ValueTree& child, int index) override;

    void configureNameAndPort();
    void wireToolBar         (juce::UndoManager& undoManager);
    void wireToolSelection   ();
    void showSelectedTool    ();

    OrnamentLibraries&  ornamentLibraries;
    PublishedLibraries& publishedLibraries;
    OrnamentToolBar&    toolBar;

    OrnamentSymbolEditor   symbolEditor;
    KitUI::ValueEditor nameEditor;
};
