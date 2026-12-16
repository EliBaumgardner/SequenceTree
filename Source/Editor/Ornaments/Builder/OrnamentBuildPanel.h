#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "OrnamentCanvas.h"
#include "FigureDocument.h"
#include "OrnamentFigureController.h"
#include "OrnamentSymbolEditor.h"
#include "Editor/Ornaments/Bar/OrnamentToolBar.h"
#include <ArsNovaUI/Canvas/DynamicPort.h>
#include <ArsNovaUI/Editors/ValueEditor.h>

/*
    OrnamentBuildPanel edits the ornament selected in OrnamentSelectionPanel. The figure
    determines which notes play. The symbol identifies the ornament on the graph.
    OrnamentBuildPanel::showActiveOrnament loads both views when the selection changes.

    OrnamentBuildPanel::publishOrnament saves the completed ornament to its library on disk.
*/

class OrnamentLibraries;
class PublishedLibraries;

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
    ArsNovaUI::DynamicPort   port;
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
    void wireToolBar(OrnamentToolBar& toolBar, juce::UndoManager& undoManager);
    void wireViewToggle(OrnamentToolBar& toolBar);
    void wireClickModeMirror();
    void wireToolSelection(OrnamentToolBar& toolBar);

    OrnamentLibraries&  ornamentLibraries;
    PublishedLibraries& publishedLibraries;
    OrnamentToolBar&    toolBar;

    OrnamentSymbolEditor   symbolEditor;
    ArsNovaUI::ValueEditor nameEditor;
};
