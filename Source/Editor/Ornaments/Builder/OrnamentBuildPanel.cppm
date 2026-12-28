export module SequenceTree.Editor:OrnamentBuildPanel;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Processor;

import :FigureDocument;
import :OrnamentCanvas;
import :OrnamentFigureController;
import :OrnamentSymbolEditor;
import :OrnamentToolBar;

/*
    OrnamentBuildPanel lets the user compose an ornament and draw the symbol that will appear
    above each note it decorates. Selecting a different ornament in the library switches both
    editors together so the next stroke belongs to the newly selected phrase. Publish asks before
    it replaces a version of the ornament that another patch published to the shared library.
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

    enum class Replacing;

    void applyView         ();
    void showActiveOrnament();
    void refreshFigure     ();
    void publishOrnament   (Replacing replacing);

    void valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property) override;
    void valueTreeChildAdded     (juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved   (juce::ValueTree& parent, juce::ValueTree& child, int index) override;

    void configureNameAndPort();
    void wireToolBar         ();
    void wireToolSelection   ();
    void showSelectedTool    ();

    enum class Replacing { TakenVersion, AnyVersion };

    OrnamentLibraries&  ornamentLibraries;
    PublishedLibraries& publishedLibraries;
    OrnamentToolBar&    toolBar;

    OrnamentSymbolEditor   symbolEditor;
    KitUI::ValueEditor nameEditor;

    JuceKit::TreeWatcher librariesWatcher { *this, ornamentLibraries.libraries };
    JuceKit::TreeWatcher figureWatcher    { canvas.treeListener, document.nodes };
};
