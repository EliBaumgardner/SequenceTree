#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "OrnamentCanvas.h"
#include "FigureDocument.h"
#include "OrnamentFigureController.h"
#include "OrnamentSymbolEditor.h"
#include <ArsNovaUI/Bars/Bar.h>
#include <ArsNovaUI/Buttons/ButtonPane.h>
#include <ArsNovaUI/Canvas/DynamicPort.h>
#include <ArsNovaUI/Editors/ValueEditor.h>

/*
    The editing side of the ornament window, for the ornament chosen in the library. It shows either
    the figure - the canvas where the ornament's notes are built, with tools to place notes and to
    pick the host note, which stands for the note the ornament is played on - or the editor for its
    symbol. Its title bar has buttons to undo, redo, switch views and publish, which is enabled once
    the figure is complete and has unpublished changes. It follows the chosen ornament and reloads
    both views when that changes.

    OrnamentWindow owns it.
*/

class OrnamentLibraries;

class OrnamentBuildPanel : public juce::Component, private juce::ValueTree::Listener
{
public:

    OrnamentBuildPanel(OrnamentLibraries& ornamentLibraries, juce::ValueTree canvasSettings, juce::UndoManager& undoManager);
    ~OrnamentBuildPanel() override;

    void paint  (juce::Graphics& graphics) override;
    void resized() override;

    int minimumWidth() const;

    class BuildTitlebar : public ArsNovaUI::Bar
    {
    public:

        BuildTitlebar();

        ArsNovaUI::ButtonPane nodePane;
        ArsNovaUI::ButtonPane undoRedoPane;
        ArsNovaUI::ButtonPane symbolPane;
        ArsNovaUI::ButtonPane publishPane;

        ArsNovaUI::IconButton* hostButton    = nullptr;
        ArsNovaUI::IconButton* nodeButton    = nullptr;
        ArsNovaUI::IconButton* symbolButton  = nullptr;
        ArsNovaUI::IconButton* publishButton = nullptr;

    private:

        void resized() override;
    };

    enum class BuildView { Figure, Symbol };

    static constexpr int titlebarHeight  = 28;
    static constexpr int titlebarGaps = 3;
    static constexpr int nameHeight      = 20;
    static constexpr int nameInset       = 6;

    static constexpr float titlebarInsetRatio = 0.143f;
    static constexpr float nameWidthRatio     = 0.22f;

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

    void valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property) override;
    void valueTreeChildAdded     (juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved   (juce::ValueTree& parent, juce::ValueTree& child, int index) override;

    OrnamentLibraries& ornamentLibraries;

    BuildTitlebar          titlebar;
    OrnamentSymbolEditor   symbolEditor;
    ArsNovaUI::ValueEditor nameEditor;
};
