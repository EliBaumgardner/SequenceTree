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
    The editing side of the ornament window, for the ornament chosen in the library. It shows either
    the figure - the canvas where the ornament's notes are built, with tools to place notes and to
    pick the host note, which stands for the note the ornament is played on - or the editor for its
    symbol. Its tools - undo, redo, switching views, publish, and the host and node tools - are
    buttons in the tool bar beside the list panel, which it is given and wires; publish writes the
    ornament into its library on disk and is enabled once the figure is complete and differs from
    the copy last published or taken from disk. It follows the chosen ornament and reloads both
    views when that changes or its figure is replaced.

    OrnamentWindow owns it.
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
