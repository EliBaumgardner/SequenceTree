#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <optional>

#include <ArsNovaUI/Buttons/ButtonPane.h>
#include <ArsNovaUI/Editors/LabeledEditor.h>
#include "Processor/Document/Ornaments/OrnamentLibraries.h"
#include "Processor/Document/Ornaments/OrnamentSymbol.h"

/*
    The drawing area for an ornament's symbol, the small picture shown on the canvas where the
    ornament is applied. A pencil draws strokes and an eraser removes them, both at a chosen size,
    and a button clears the symbol. Strokes are stored relative to the square, so the symbol scales
    to any size, and each edit is an undo step.

    OrnamentBuildPanel shows it in place of the figure.
*/

class OrnamentSymbolEditor : public juce::Component
{
public:

    OrnamentSymbolEditor(OrnamentLibraries& ornamentLibraries, juce::UndoManager& undoManager);

    void paint  (juce::Graphics& graphics) override;
    void resized() override;

    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;
    void mouseUp  (const juce::MouseEvent& event) override;
    void mouseMove(const juce::MouseEvent& event) override;
    void mouseExit(const juce::MouseEvent& event) override;

    juce::MouseCursor getMouseCursor() override;

    enum class SymbolTool { Pencil, Eraser };

    static constexpr float pointSpacing      = 2.0f;
    static constexpr float drawingInsetRatio = 0.1f;

    static constexpr int clearButtonSize  = 22;
    static constexpr int clearButtonInset = 6;
    static constexpr int toolPaneHeight   = 26;
    static constexpr int toolPaneInset    = 6;

    static constexpr float eraserStepRatio = 0.5f;
    static constexpr float dashLength      = 2.0f;
    static constexpr float percent         = 100.0f;

    static constexpr double minBrushPercent = 1.0;
    static constexpr double maxBrushPercent = 20.0;

    static constexpr int brushDecimalPlaces = 1;
    static constexpr int sizeLabelWidth     = 30;
    static constexpr int sizeEditorWidth    = 44;
    static constexpr int sizeFieldGap       = 4;

    juce::ValueTree ornament;
    SymbolTool      tool = SymbolTool::Pencil;

    float brushWidth = OrnamentSymbol::defaultStrokeWidth;

    ArsNovaUI::ButtonPane    toolPane;
    ArsNovaUI::IconButton    clearButton;
    ArsNovaUI::LabeledEditor sizeField;

private:

    void configureToolButtons();
    void configureSizeField  ();

    void eraseAlong(juce::Point<float> target);

    OrnamentLibraries& ornamentLibraries;
    juce::UndoManager& undoManager;

    juce::Rectangle<float> drawingArea;

    juce::Path stroke;

    juce::Point<float> lastPoint;

    std::optional<juce::Point<float>> cursorPosition;
};
